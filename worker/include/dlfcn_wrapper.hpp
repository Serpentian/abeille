#ifndef ABEILLE_WORKER_DLFCH_WRAPPER_HPP_
#define ABEILLE_WORKER_DLFCH_WRAPPER_HPP_

#include <dlfcn.h>

#include <string>

namespace abeille {
namespace worker {

class DLFCNWrapper {
 public:
  DLFCNWrapper(const std::string &filename, int flag) noexcept;
  ~DLFCNWrapper() noexcept;

  void *GetAddress(const std::string &symbol) const;

 private:
  void *descriptor_;
};

}  // namespace worker
}  // namespace abeille

#endif  // ABEILLE_WORKER_DLFCH_WRAPPER_HPP_