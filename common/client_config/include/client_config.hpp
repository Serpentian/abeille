#ifndef ABEILLE_USER_CONFIG_HPP_
#define ABEILLE_USER_CONFIG_HPP_

#include <string>
#include <vector>

#include "common/errors/include/errors.hpp"

namespace abeille {
namespace common {

// Using Meyer's Singleton pattern.
struct ClientConfig {
  static ClientConfig &Instance() {
    static ClientConfig instance;
    return instance;
  }

  // Init initializes client config from the provided json file.
  error Init(const std::string &config_path);

  // Raft cluster addresses.
  std::vector<std::string> cluster_addresses;
};

}  // namespace common
}  // namespace abeille

#endif  // ABEILLE_USER_CONFIG_HPP_
