#ifndef ABEILLE_RAFT_STATE_MACHINE_H_
#define ABEILLE_RAFT_STATE_MACHINE_H_

#include <functional>
#include <unordered_map>

#include "common/errors/include/errors.hpp"
#include "raft/consensus/log/include/log.hpp"
#include "raft/consensus/raft/include/raft_consensus.hpp"
#include "raft/task_manager/include/task_manager.hpp"

namespace abeille {
namespace raft {

class TaskManager;

struct TaskIDWrapper {
  TaskIDWrapper(const std::string &filename, uint64_t client_id) noexcept
      : filename_(filename), client_id_(client_id) {}

  bool operator==(const TaskIDWrapper &other) const noexcept {
    return filename_ == other.filename_ && client_id_ == other.client_id_;
  }

  struct Hash {
    size_t operator()(const TaskIDWrapper &tw) const noexcept {
      return std::hash<std::string>{}(tw.filename_ +
                                      std::to_string(tw.client_id_));
    }
  };

  std::string filename_;
  uint64_t client_id_ = 0;
};

class StateMachine {
 public:
  typedef std::shared_ptr<Log> LogRef;
  typedef TaskManager& TaskMgrRef;
  typedef error Status;
  typedef std::unordered_map<TaskIDWrapper, TaskWrapper, TaskIDWrapper::Hash>
      HashTable;

  explicit StateMachine(LogRef log, TaskMgrRef mgr) : log_(log), mgr_(mgr) {}
  Index GetCommitIndex() const noexcept { return commit_index_; }
  void Commit(Index index, bool is_leader) noexcept;

 private:
  Status applyCommand(Log::EntryConstReference entry, bool is_leader) noexcept;

  // Reaching consensus on this data:
  HashTable assigned_;
  HashTable completed_;

  // Index of the last commited entry
  Index commit_index_ = 0;

  LogRef log_;
  TaskMgrRef mgr_;
};

}  // namespace raft
}  // namespace abeille

#endif  // ABEILLE_RAFT_STATE_MACHINE_H_
