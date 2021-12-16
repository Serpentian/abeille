#include "raft/consensus/state_machine/include/state_machine.hpp"

#include "common/utils/include/logger.hpp"

#define ASSIGNED TaskStatus::TASK_STATUS_ASSIGNED;
#define COMPLETED TaskStatus::TASK_STATUS_COMPLETED;

namespace abeille {
namespace raft {

void StateMachine::Commit(Index index, bool is_leader) noexcept {
  for (Index idx = commit_index_ + 1; idx <= index; ++idx) {
    auto status = applyCommand((*log_)[idx], is_leader);
    if (!status.ok()) {
      LOG_ERROR("Error while applying commited entry");
    }
  }

  LOG_INFO("Updating commit index from %lu to %lu", commit_index_, index);
  commit_index_ = index;
}

error StateMachine::applyCommand(Log::EntryConstReference entry,
                                 bool is_leader) noexcept {
  auto tw = TaskIDWrapper("duck", entry.task_wrapper().task_id().client_id());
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

}  // namespace raft
}  // namespace abeille
