#include "worker/include/libs_registry.hpp"

#include <fstream>

#include "common/utils/include/logger.hpp"

namespace abeille {
namespace worker {

void LibsRegistry::SetLibsDirPath(const std::string &libs_dir_path) noexcept {
  libs_dir_path_ = libs_dir_path;
}

error LibsRegistry::SaveLibrary(uint64_t user_id, const Bytes &bytes) {
  std::string filepath = GetFilepath(user_id);
  std::ofstream sl_file(filepath, std::ios::trunc);
  if (!sl_file.good()) {
    return error("failed to open file for output");
  }

  sl_file << bytes;
  sl_file.close();

  return error();
}

std::string LibsRegistry::GetFilepath(uint64_t user_id) const noexcept {
  return libs_dir_path_ / ("libtask-" + std::to_string(user_id) + ".so");
}

}  // namespace worker
}  // namespace abeille
