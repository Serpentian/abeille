#include "worker/include/dlfcn_wrapper.hpp"

namespace abeille {
namespace worker {

DLFCNWrapper::DLFCNWrapper(const std::string &filename, int flag) noexcept
    : descriptor_(dlopen(filename.c_str(), flag)) {}

DLFCNWrapper::~DLFCNWrapper() noexcept { dlclose(descriptor_); }

void *DLFCNWrapper::GetAddress(const std::string &symbol) const {
  if (!descriptor_) {
    return nullptr;
  }
  return dlsym(descriptor_, symbol.c_str());
}

}  // namespace worker
}  // namespace abeille
