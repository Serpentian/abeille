#include "worker/include/task_registry.hpp"

#include <filesystem>
#include <fstream>

#include "worker/include/abstract_task.hpp"
#include "worker/include/dlfcn_wrapper.hpp"

namespace abeille {
namespace worker {

TaskRegistry::TaskRegistry(const std::string &libs_dir_path) noexcept : libs_dir_path_(libs_dir_path) {}

error TaskRegistry::SaveSharedLibrary(uint64_t user_id, const Bytes &bytes) {
  std::string filename = generateFilename(user_id);

  std::string filepath = libs_dir_path_.concat(filename).string();
  std::ofstream sl_file(filepath, std::ios::trunc);
  if (!sl_file.good()) {
    return error("failed to open file for output");
  }

  sl_file << bytes;
  sl_file.close();

  shared_libraries_[user_id] = filepath;

  return error();
}

error TaskRegistry::ProcessTaskData(uint64_t user_id, const Bytes &task_data, Bytes &task_result) const {
  auto it = shared_libraries_.find(user_id);
  if (it == shared_libraries_.end()) {
    return error("could not find shared library file");
  }

  std::string filepath = it->second;
  auto handle = DLFCNWrapper(filepath, RTLD_LAZY);
  auto func_ptr = handle.GetAddress(ProcessAbstractTaskDataFuncName);
  if (!func_ptr) {
    return error("failed to get address of the function");
  }

  auto func = reinterpret_cast<decltype(&ProcessAbstractTaskData)>(func_ptr);
  error err = func(task_data, task_result);
  if (!err.ok()) {
    return err;
  }

  return error();
}

std::string TaskRegistry::generateFilename(uint64_t user_id) const noexcept {
  return "libtask-" + std::to_string(user_id) + ".so";
}

}  // namespace worker
}  // namespace abeille
