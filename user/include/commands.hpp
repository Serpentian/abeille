#ifndef ABEILLE_USER_COMMANDS_HPP_
#define ABEILLE_USER_COMMANDS_HPP_

#include "common/utils/include/cli.hpp"
#include "user/include/user_client.hpp"

using abeille::cli::CLI;
using abeille::user::Client;

namespace abeille {
namespace user {
namespace commands {

std::string UploadData(CLI::args_type args);
std::string UploadDataDirectory(CLI::args_type args);
std::string Status(CLI::args_type args);
std::string SaveResults(CLI::args_type args);

error uploadData(const std::string &filepath) noexcept;

static const CLI::handlers_map handlers({{"ud", UploadData},
                                         {"udd", UploadDataDirectory},
                                         {"status", Status}});

static const CLI::handlers_helper helpers(
    {{"ud <filename>", "uploads data from <filename> to the raft cluster"},
     {"udd <dirpath>", "uploads data from <dirpath> to the raft cluster"},
     {"status", "prints current status of all tasks"}});

}  // namespace commands
}  // namespace user
}  // namespace abeille

#endif  // ABEILLE_USER_COMMANDS_HPP_
