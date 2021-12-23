#ifndef ABEILLE_USER_API_HPP_
#define ABEILLE_USER_API_HPP_

#include <memory>

#include "common/errors/include/errors.hpp"
#include "user/include/user_client.hpp"

namespace abeille {
namespace user {

class API {
 public:
  // virtual error GetStatus() const noexcept = 0;
  virtual error UploadTaskData(const std::string filename, const std::string &json) noexcept = 0;
  // virtual error GetTaskResult(Bytes &task_result) noexcept = 0;
};

class APIImpl : public API {
 public:
  explicit APIImpl(std::shared_ptr<Client> client) noexcept;

  error UploadTaskData(const std::string filename, const std::string &task_data) noexcept override;

 private:
  std::shared_ptr<Client> client_;
};

}  // namespace user
}  // namespace abeille

#endif  // ABEILLE_USER_API_HPP_
