#ifndef ABEILLE_USER_REGISTRY_HPP_
#define ABEILLE_USER_REGISTRY_HPP_

#include <filesystem>
#include <queue>
#include <string>
#include <unordered_map>

#include "common/errors/include/errors.hpp"
#include "common/rpc/proto/abeille.grpc.pb.h"
#include "common/utils/include/types.hpp"
#include "user/include/user_client.hpp"
#include "user/proto/task.pb.h"

namespace abeille {
namespace user {

struct Registry {
  struct TaskDescription {
    std::string filename;
    Bytes task_data;
  };

  enum TaskStatus { PENDING, COMPLETED };
  static constexpr const char *TaskStatusName[] = {"pending", "completed"};

  static Registry &Instance() {
    static Registry instance;
    return instance;
  }

  error Init(const std::string &filepath) noexcept;

  void SetTaskDataDirectory(const std::string &dirpath) noexcept;
  void SetTaskResultsDirectory(const std::string &dirpath) noexcept;

  error LoadSharedTaskLibrary(const std::string &filepath) noexcept;
  error SaveTaskResult(const std::string &filename,
                       const Bytes &task_result) const noexcept;

  std::queue<TaskDescription> task_descriptions;
  std::unordered_map<std::string, TaskStatus> task_statuses;

  std::filesystem::path task_data_dir;
  std::filesystem::path task_results_dir;

  std::string shared_task_library;

  inline static Client user_client;
};

}  // namespace user
}  // namespace abeille

#endif  // ABEILLE_USER_REGISTRY_HPP_
