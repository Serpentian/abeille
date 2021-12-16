#ifndef ABEILLE_WORKER_LIBS_REGISTRY_HPP_
#define ABEILLE_WORKER_LIBS_REGISTRY_HPP_

#include <filesystem>
#include <string>

#include "common/errors/include/errors.hpp"
#include "common/utils/include/types.hpp"

namespace abeille {
namespace worker {

class LibsRegistry {
 public:
  static LibsRegistry &Instance() {
    static LibsRegistry instance;
    return instance;
  }

  void SetLibsDirPath(const std::string &libs_dir_path) noexcept;

  error SaveLibrary(uint64_t user_id, const Bytes &lib);

  std::string GetFilepath(uint64_t user_id) const noexcept;

 private:
  std::filesystem::path libs_dir_path_;
};

}  // namespace worker
}  // namespace abeille

#endif  // ABEILLE_WORKER_LIBS_REGISTRY_HPP_
