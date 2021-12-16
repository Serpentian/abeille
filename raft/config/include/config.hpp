#ifndef ABEILLE_CONFIG_H
#define ABEILLE_CONFIG_H

#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "common/rpc/proto/abeille.grpc.pb.h"
#include "common/utils/include/logger.hpp"
#include "common/utils/include/types.hpp"

namespace abeille {
namespace raft {

// GetInstance is thread safe, setters are not
// Config file will overwrite all settings (if the will be encountered)
class Config {
  static std::shared_ptr<Config> instance_;
  static std::once_flag flag_;

  Config() noexcept = default;
  Config(const Config&) = delete;
  Config& operator=(const Config&) = delete;

 public:
  typedef std::vector<std::string> AddressContainer;

  static Config& GetInstance() {
    std::call_once(flag_, []() { Config::instance_.reset(new Config()); });
    return *Config::instance_;
  };

  bool IsOk() const noexcept;
  void JsonInit(std::ifstream& file);
  void ProtoInit(const RaftConfig& proto) noexcept;

  const uint64_t& GetId() const noexcept { return id_; }
  const std::string& GetWorkerAddress() const noexcept;
  const std::string& GetUserAddress() const noexcept { return user_address_; }
  const std::string& GetRaftAddress() const noexcept { return raft_address_; }
  const AddressContainer& GetPeers() const noexcept { return peers_; }
  bool IsSnaphoting() const noexcept { return !snapshot_to.empty(); }
  bool IsRestoring() const noexcept { return is_restoring_; }
  const Index& GetSnapshotAfter() const noexcept { return snapshot_after_; }
  const std::string& GetFileName() const noexcept;
  const std::string& GetSnapshotTo() const noexcept;
  RaftConfig* GetProtoConfig() noexcept { return &proto_config_; }

  void SetFileName(std::string& str) noexcept { raft_file_name_ = str; }
  void SetRestoring(bool flag) noexcept { is_restoring_ = flag; }
  void SetSnapshotAfter(uint64_t after) noexcept { snapshot_after_ = after; }
  void SetSnapshotTo(std::string& str) noexcept { snapshot_to = str; }

  ~Config() = default;

 private:
  AddressContainer peers_;
  std::string user_address_;
  std::string raft_address_;
  std::string worker_address_;
  Index snapshot_after_ = 20;
  std::string snapshot_to;
  RaftConfig proto_config_;
  ServerId id_ = 0;
  bool is_restoring_ = false;
  // Config / snaphot file name
  std::string raft_file_name_;
};

}  // namespace raft
}  // namespace abeille

#endif  // ABEILLE_CONFIG_H
