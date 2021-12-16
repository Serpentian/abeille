#ifndef ABEILLE_USER_COMMANDS_HPP_
#define ABEILLE_USER_COMMANDS_HPP_

#include "common/client_config/include/client_config.hpp"
#include "common/utils/include/cli.hpp"
#include "user/include/user_client.hpp"

using abeille::cli::CLI;
using abeille::common::ClientConfig;
using abeille::user::Client;

namespace abeille {
namespace user {
namespace commands {

static constexpr const char SHARED_LIBRARY_FILEPATH[] = "build/user/libtask.so";

struct Wrapper {
  Wrapper() noexcept;
  void RunUserClient();

  CLI::handlers_map handlers;
  CLI::handlers_helper helper;

  inline static Client user_client;
};

std::string UploadData(CLI::args_type args);

std::string Status(CLI::args_type args);

}  // namespace commands
}  // namespace user
}  // namespace abeille

#endif  // ABEILLE_USER_COMMANDS_HPP_
