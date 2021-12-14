#ifndef ABEILLE_CONFIG_H
#define ABEILLE_CONFIG_H

#include <fstream>
#include <string>
#include <vector>
#include <memory>
#include <mutex>

#include "common/utils/include/types.hpp"

namespace abeille {
namespace raft {

// Used only for initialization of the Raft Node
class Config {

  static std::shared_ptr<Config> instance_;
  static std::once_flag flag_;

  Config() noexcept = default;
  Config(const Config&) = delete;
  Config& operator=(const Config&) = delete;

 public:
  typedef std::vector<std::string> AddressContainer;

  bool IsOk() const noexcept;
  void Init(std::ifstream &file);

  static Config& GetInstance() {
    std::call_once(flag_, []() { Config::instance_.reset(new Config()); });
    return *Config::instance_;
  };

  uint64_t GetId() const noexcept { return id_; }
  std::string GetUserAddress() const noexcept { return user_address_; }
  std::string GetRaftAddress() const noexcept { return raft_address_; }
  std::string GetWorkerAddress() const noexcept { return worker_address_; }
  const AddressContainer &GetPeers() const noexcept { return peers_; }

  ~Config() = default;

 private:
  AddressContainer peers_;
  std::string user_address_;
  std::string raft_address_;
  std::string worker_address_;
  ServerId id_ = 0;
};


}  // namespace raft
}  // namespace abeille

#endif  // ABEILLE_CONFIG_H
