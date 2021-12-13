#ifndef ABEILLE_WORKER_TASK_REGISTRY_HPP_
#define ABEILLE_WORKER_TASK_REGISTRY_HPP_

#include <filesystem>
#include <string>
#include <unordered_map>

#include "common/errors/include/errors.hpp"
#include "common/utils/include/types.hpp"

namespace abeille {
namespace worker {

class TaskRegistry {
 public:
  explicit TaskRegistry(const std::string &libs_dir_path) noexcept;

  error SaveSharedLibrary(uint64_t user_id, const Bytes &bytes);
  error ProcessTaskData(uint64_t user_id, const Bytes &task_data, Bytes &task_result) const;

 private:
  std::string generateFilename(uint64_t user_id) const noexcept;

 private:
  std::filesystem::path libs_dir_path_;
  std::unordered_map<uint64_t, std::string> shared_libraries_;
};

}  // namespace worker
}  // namespace abeille

#endif  // ABEILLE_WORKER_TASK_REGISTRY_HPP_
