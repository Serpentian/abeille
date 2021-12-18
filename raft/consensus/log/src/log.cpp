#include "raft/consensus/log/include/log.hpp"

#include <fstream>

#include "common/utils/include/logger.hpp"

namespace abeille {
namespace raft {

// ---------------------- Getters ----------------------------//

// if idx == 0, then return last logged term else, log_[idx].term
Term Log::GetTerm(Index idx) noexcept {
  std::lock_guard<std::mutex> lck(mutex_);
  if (log_.empty()) {
    return 0;
  }
  return idx == 0 ? log_.back().term() : log_[idx - 1 - snapshot_index_].term();
}

Index Log::LastIndex() noexcept {
  std::lock_guard<std::mutex> lck(mutex_);
  return log_.size() + snapshot_index_;
}

Index Log::StartIndex() noexcept {
  std::lock_guard<std::mutex> lck(mutex_);
  return snapshot_index_ + 1;
}

Log::EntryConstReference Log::operator[](size_t pos) {
  std::lock_guard<std::mutex> lck(mutex_);
  return log_[pos - 1 - snapshot_index_];
}

bool Log::HasEntryWith(Index idx, Term term) noexcept {
  std::lock_guard<std::mutex> lck(mutex_);
  return log_[idx - 1 - snapshot_index_].term() == term;
}

// ---------------------- Modifiers ----------------------------//

// These one cannot be commited and, consequently snapshoted
size_t Log::Purge(Index index) noexcept {
  std::lock_guard<std::mutex> lck(mutex_);

  size_t count = 0;
  for (; log_.size() + snapshot_index_ > index; ++count) {
    log_.pop_back();
  }

  return count;
}

void Log::Append(Log::EntryConstReference entry) noexcept {
  std::lock_guard<std::mutex> lck(mutex_);
  log_.push_back(entry);
}

void Log::Discard() noexcept {
  std::lock_guard<std::mutex> lck(mutex_);
  log_.clear();
}

size_t Log::DropBefore(Index idx) noexcept {
  std::lock_guard<std::mutex> lck(mutex_);

  size_t count = 0;
  for (; log_.size() + snapshot_index_ > idx; ++count) {
    log_.pop_front();
  }

  return count;
}

void Log::SetSnapshotIndex(Index idx) noexcept {
  std::lock_guard<std::mutex> lck(mutex_);
  snapshot_index_ = idx;
}

}  // namespace raft
}  // namespace abeille
