#include "raft/consensus/log/include/log.hpp"

#include <fstream>

#include "common/utils/include/logger.hpp"

namespace abeille {
namespace raft {

// Purge removes all entries with index greater
// than the provided one and returns their amount
size_t Log::Purge(Index index) noexcept {
  std::lock_guard<std::mutex> guard(mutex_);
  size_t count = 0;
  while (log_.size() > index) {
    ++count;
    log_.pop_back();
  }

  log_state_changed_.notify_all();
  return count;
}

void Log::Init(std::unique_ptr<Snapshot>&& snapshot) noexcept {
  std::lock_guard<std::mutex> guard(mutex_);
  auto entries = snapshot->mutable_entries();
  assert(log_.size() == 0);
  log_ = std::move(std::vector<Entry>(entries->begin(), entries->end()));
  commit_index_ = snapshot->commit_index();
  LOG_INFO("Log was successfully restored. It's size: %zu", log_.size());
}

void Log::Run() noexcept {
  if (config_.IsSnaphoting()) {
    LOG_INFO("Node's snaphoting is enabled");
    snapshot_thread_ = std::thread(&Log::snapshotThreadMain, this);
  }
}

void Log::snapshotThreadMain() noexcept {
  Index snapshot_after = config_.GetSnapshotAfter();
  std::unique_lock<std::mutex> lock_guard(mutex_);
  while (!exiting_) {
    /*
    LOG_DEBUG("commit idx: %lu", commit_index_);
    LOG_DEBUG("snapshot idx: %lu", snapshoted_index_);
    LOG_DEBUG("after: %lu", snapshot_after);
    */
    if ((commit_index_ - snapshoted_index_) >= snapshot_after ||
        snapshoted_index_ != 0) {
      if (!snapshot().ok()) {
        LOG_ERROR("Snapshoting failed");
      } else {
        LOG_INFO("Snaphot was done");
      }
    }
    log_state_changed_.wait(lock_guard);
  }
}

Log::Status Log::snapshot() noexcept {
  Snapshot snapshot;
  Status failure = Status(Status::Code::FAILURE);
  std::string file_name = config_.GetSnapshotTo();

  // Reading previous snapshot
  if (snapshoted_index_ != 0) {
    std::ifstream input(file_name, std::ios::in | std::ios::binary);
    if (!input.is_open()) {
      LOG_ERROR("Unable to open snapshot file %s", file_name.c_str());
      return failure;
    } else if (!snapshot.ParseFromIstream(&input)) {
      LOG_ERROR("Failed to parse snapshot file");
      return failure;
    }
    input.close();
  }

  // Snapshot filling
  snapshot.set_allocated_config(config_.GetProtoConfig());
  snapshot.set_commit_index(commit_index_);
  for (Index i = snapshoted_index_; i < commit_index_; ++i) {
    Entry* snap_entr = snapshot.add_entries();
    Entry to_copy(log_[i]);
    snap_entr->CopyFrom(to_copy);
  }

  // Snapshot writing
  std::ofstream output(file_name,
                       std::ios::out | std::ios::trunc | std::ios::binary);
  if (!snapshot.SerializeToOstream(&output)) {
    LOG_ERROR("Failed to write snapshot");
    return failure;
  }
  output.close();
  snapshot.release_config();

  snapshoted_index_ = commit_index_ - 1;
  return Status();
}

void Log::SetCommitIndex(Index idx) noexcept {
  std::lock_guard<std::mutex> guard(mutex_);
  commit_index_ = idx;
  log_state_changed_.notify_all();
}

void Log::Shutdown() noexcept {
  if (!exiting_) {
    exiting_ = true;
    log_state_changed_.notify_all();
    if (snapshot_thread_.joinable()) {
      snapshot_thread_.join();
    }

    LOG_INFO("Raft log was shutted down");
  }
}

// Append appends an entry to log
void Log::Append(Log::EntryConstReference entry) noexcept {
  std::lock_guard<std::mutex> guard(mutex_);
  log_.push_back(entry);
  log_state_changed_.notify_all();
}

Term Log::LastTerm() const noexcept {
  if (log_.empty()) {
    return 0;
  }
  return log_.back().term();
}

Index Log::LastIndex() const noexcept { return log_.size(); }

Log::EntryConstReference Log::operator[](size_t pos) const {
  return log_[pos - 1];
}

}  // namespace raft
}  // namespace abeille
