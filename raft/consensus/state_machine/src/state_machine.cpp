#include "raft/consensus/state_machine/include/state_machine.hpp"

#include <unistd.h>
#include <signal.h>

#include <chrono>

#include "common/utils/include/logger.hpp"

namespace abeille {
namespace raft {

// Index must be checked before invoking this method!
// These entries cannot be snapshoted before commiting
void StateMachine::Commit(Index index, bool is_leader) noexcept {
  std::lock_guard<std::mutex> guard(mutex_);

  for (Index idx = commit_index_ + 1; idx <= index; ++idx) {
    auto status = applyCommand(log_[idx], is_leader);
    if (!status.ok()) {
      LOG_ERROR("Error while applying commited entry");
    }
  }

  LOG_INFO("Updating commit index from %lu to %lu", commit_index_, index);
  commit_index_ = index;
  commit_term_ = log_.GetTerm(index);

  state_changed_.notify_all();
}

// no internal lock!
error StateMachine::applyCommand(Log::EntryConstReference entry,
                                 bool is_leader) noexcept {
  auto tw = TaskIDWrapper(entry.task_wrapper().task_id());
  auto task_pair = std::make_pair(tw, entry.task_wrapper());
  auto failure = error(error::Code::FAILURE);

  if (entry.command() == RaftCommand::RAFT_COMMAND_ADD) {
    auto add_task_status = entry.add_request().to();
    if (add_task_status == TaskStatus::TASK_STATUS_ASSIGNED) {
      assigned_.insert(task_pair);
      if (is_leader) {
        error err = mgr_.ProcessTask(entry.task_wrapper());
        if (!err.ok()) {
          LOG_ERROR("%s", err.what().c_str());
          return failure;
        }
      }
    } else if (add_task_status == TaskStatus::TASK_STATUS_COMPLETED) {
      completed_.insert(task_pair);
    } else {
      LOG_ERROR("Unknown add_to task status");
      return failure;
    }
  } else if (entry.command() == RaftCommand::RAFT_COMMAND_MOVE) {
    auto move_to_task_status = entry.move_request().to();
    auto move_from_task_status = entry.move_request().from();

    if (move_from_task_status == TaskStatus::TASK_STATUS_ASSIGNED) {
      assigned_.erase(tw);
    } else if (move_from_task_status == TaskStatus::TASK_STATUS_COMPLETED) {
      LOG_WARN("Deleting completed task from state machine");
      completed_.erase(tw);
    } else {
      LOG_ERROR("Unknown move_from task status");
      return failure;
    }

    if (move_to_task_status == TaskStatus::TASK_STATUS_ASSIGNED) {
      assigned_.insert(task_pair);
      if (is_leader) {
        error err = mgr_.ProcessTask(entry.task_wrapper());
        if (!err.ok()) {
          LOG_ERROR("%s", err.what().c_str());
          return failure;
        }
      }
    } else if (move_to_task_status == TaskStatus::TASK_STATUS_COMPLETED) {
      completed_.insert(task_pair);
      if (is_leader) {
        error err = mgr_.SendTaskResult(entry.task_wrapper());
        if (!err.ok()) {
          LOG_ERROR("%s", err.what().c_str());
          return failure;
        }
      }
    } else {
      LOG_ERROR("Unknown move_to task status");
      return failure;
    }
  } else {
    LOG_ERROR("Unknown Entry's command");
    return failure;
  }

  return error();
}

// ----------------- Snapshotting logic ----------------- //

void StateMachine::Run() noexcept {
  try {
    ipc_ = std::make_unique<SnapshotIPC>();
  } catch (const std::system_error& err) {
    LOG_ERROR(err.what());
    return;
  }

  snapshot_thread_ = std::thread(&StateMachine::snapshotThreadMain, this);
}

void StateMachine::Shutdown() noexcept {
  if (!exiting_) {
    exiting_ = true;
    state_changed_.notify_all();
    if (snapshot_thread_.joinable()) {
      snapshot_thread_.join();
    }

    // Zombie process otherwise!!!
    if (pid_ > 0) {
      kill(pid_, SIGKILL);
    }

    LOG_INFO("State machine was shutted down successfully");
  }
}

void StateMachine::Reset(const Snapshot& snapshot) noexcept {
  assert(snapshot.assigned_ids_size() == snapshot.assigned_tasks_size());
  assert(snapshot.completed_ids_size() == snapshot.completed_tasks_size());

  std::lock_guard<std::mutex> guard(mutex_);

  assigned_.clear();
  completed_.clear();

  auto assigned_ids = snapshot.assigned_ids();
  auto assigned_tasks = snapshot.assigned_tasks();
  for (int i = 0; i < snapshot.assigned_ids_size(); ++i) {
    auto pair =
        std::make_pair(TaskIDWrapper(assigned_ids[i]), assigned_tasks[i]);
    assigned_.insert(pair);
  }

  auto completed_ids = snapshot.completed_ids();
  auto completed_tasks = snapshot.completed_tasks();
  for (int i = 0; i < snapshot.completed_ids_size(); ++i) {
    auto pair =
        std::make_pair(TaskIDWrapper(completed_ids[i]), completed_tasks[i]);
    completed_.insert(pair);
  }

  // snapshot will be created automatically in fork if needed
  // don't want to create snapshot here, because it may lock
  // state machine for a long time
  snapshotted_index_ = 0;
  snapshotted_term_ = 0;

  commit_index_ = snapshot.last_index();
  commit_term_ = snapshot.last_term();

  state_changed_.notify_all();
}

void StateMachine::snapshotThreadMain() noexcept {
  LOG_INFO("Node's snaphoting is enabled");
  Index snapshot_after = config_.GetSnapshotAfter();
  Clock::time_point wait_until;

  std::unique_lock<std::mutex> lock_guard(mutex_);
  while (!exiting_) {
    // cheking status of fork & log cleaning
    wait_until = Clock::time_point::max();
    if (snapshotting) {
      updateLog();
      wait_until = Clock::now() + std::chrono::milliseconds(500);
    } else if  ((commit_index_ - snapshotted_index_) >= snapshot_after) {
      snapshot();
      wait_until = Clock::now() + std::chrono::milliseconds(500);
    }

    state_changed_.wait_until(lock_guard, wait_until);
  }
}

// we need to use copy-on-write (fork)
void StateMachine::snapshot() noexcept {
  LOG_INFO("Snapshotting...");
  auto failure = error(error::Code::FAILURE);
  snapshotting = true;
  /*
  pid_ = fork();

  if (pid_ == -1) {
    LOG_ERROR("Unable to fork for snapshotting");
    return;
  }

  if (pid_ == 0) {
    forkedSnapshot();
  }
  */


}

// works with copy of the address space. No need for lock
void StateMachine::forkedSnapshot() noexcept {
  assert(ipc_ != nullptr);
  LOG_TRACE();

  Index idx = 1;
  std::string file_name = config_.GetSnapshotTo();
  std::ofstream output(file_name,
                       std::ios::out | std::ios::trunc | std::ios::binary);

  if (!output.is_open()) {
    LOG_ERROR("Unable to open file for snapshot writing");
    ipc_->SendIndex(idx);
    exit(EXIT_FAILURE);
  }

  // snapshot filling
  Snapshot snapshot;
  snapshot.set_last_index(commit_index_);
  snapshot.set_last_term(commit_term_);

  for (auto pair : assigned_) {
    auto id = snapshot.add_assigned_ids();
    id->CopyFrom(pair.first.id_);

    auto task = snapshot.add_assigned_tasks();
    task->CopyFrom(pair.second);
  }

  for (auto pair : completed_) {
    auto id = snapshot.add_completed_ids();
    id->CopyFrom(pair.first.id_);

    auto task = snapshot.add_completed_tasks();
    task->CopyFrom(pair.second);
  }

  if (!snapshot.SerializeToOstream(&output)) {
    LOG_ERROR("Failed to write snapshot");
    ipc_->SendIndex(idx);
    exit(EXIT_FAILURE);
  }

  output.close();
  idx = commit_index_;
  ipc_->SendIndex(idx);
  exit(EXIT_SUCCESS);
}

// already locked
void StateMachine::updateLog() noexcept {
  assert(ipc_ != nullptr);
  Index snapshot_idx = ipc_->GetIndex();
  if (snapshot_idx == 0) {
    LOG_DEBUG("No message in queue. Waiting");
    return;
  }

  if (snapshot_idx == 1) {
    LOG_DEBUG("Snapshot failed");
    snapshotting = false;
    return;
  }

  Term snapshot_term = log_[snapshot_idx].term();
  log_.SetSnapshotIndex(snapshot_idx);
  size_t count = log_.DropBefore(snapshot_idx);
  snapshotted_index_ = snapshot_idx;
  snapshotted_term_ = snapshot_term;
  snapshotting = false;
  pid_ = -1;
  LOG_INFO("Snapshotted successfully. Dropped %zu entries from log", count);
}

// not initialzed if failure
StateMachine::SnapshotPtr StateMachine::GetSnapshot() const noexcept {
  SnapshotPtr snapshot = nullptr;
  auto snapshot_file = config_.GetSnapshotTo();
  std::ifstream input(snapshot_file, std::ios::in | std::ios::binary);
  if (!input.is_open()) {
    LOG_ERROR("Unable to fine file %s with snapshot", snapshot_file.c_str());
    return snapshot;
  } else {
    Snapshot temp_snapshot;
    if (!temp_snapshot.ParseFromIstream(&input)) {
      LOG_ERROR("Failed to parse snapshot file");
      return snapshot;
    }
    snapshot = std::make_unique<Snapshot>(std::move(temp_snapshot));
  }

  input.close();
  return snapshot;
}

StateMachine::Status StateMachine::SaveSnapshot(const Snapshot& snapshot) noexcept {
  auto failure = Status(Status::Code::FAILURE);
  std::string file_name = config_.GetSnapshotTo();
  std::ofstream output(file_name,
                       std::ios::out | std::ios::trunc | std::ios::binary);

  if (!output.is_open()) {
    LOG_ERROR("Unable to open file for snapshot writing");
    return failure;
  }

  if (!snapshot.SerializeToOstream(&output)) {
    LOG_ERROR("Failed to write snapshot");
    return failure;
  }

  std::lock_guard<std::mutex> guard(mutex_);
  Index last_index = snapshot.last_index();
  Term snapshot_term = log_[last_index].term();
  log_.SetSnapshotIndex(last_index);
  size_t count = log_.DropBefore(last_index);
  snapshotted_index_ = last_index;
  snapshotted_term_ = snapshot_term;
  snapshotting = false;
  LOG_INFO("Snapshot was saved successfully. Dropped %zu entries from log",
           count);

  return Status();
}

}  // namespace raft
}  // namespace abeille
