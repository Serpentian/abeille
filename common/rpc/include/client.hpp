#ifndef ABEILLE_RPC_CLIENT_HPP_
#define ABEILLE_RPC_CLIENT_HPP_

#include <grpcpp/grpcpp.h>

#include <atomic>
#include <memory>
#include <thread>

#include "common/errors/include/errors.hpp"
#include "common/utils/include/logger.hpp"

using grpc::ClientContext;

namespace abeille {
namespace rpc {

template <typename ConnReq, typename ConnResp, typename Svc>
class Client {
 public:
  using ConnStream = grpc::ClientReaderWriter<ConnReq, ConnResp>;
  using SvcStub = typename Svc::Stub;

  Client() = default;
  ~Client() noexcept {
    if (!shutdown_) {
      Shutdown();
    }
  }

  error SetClusterAddresses(
      const std::vector<std::string> &cluster_addresses) noexcept {
    if (cluster_addresses.empty()) {
      return error("empty cluster addresses");
    }
    cluster_addresses_ = cluster_addresses;
    return error();
  }

  virtual void CommandHandler(const ConnResp &resp) = 0;
  virtual void StatusHandler(ConnReq &req) = 0;

  void Run() {
    address_ = cluster_addresses_[0];
    std::thread(&Client::connect, this).detach();
  }

  void Shutdown() {
    ctx_->TryCancel();
    shutdown_ = true;
    LOG_INFO("shutting down...");
  }

 protected:
  void connect() {
    size_t index = 0;
    LOG_TRACE();
    while (!handshake() && !shutdown_) {
      LOG_ERROR("failed to connect to [%s], trying another node...",
                address_.c_str());

      address_ = cluster_addresses_[index];
      index = (index + 1) % cluster_addresses_.size();

      std::this_thread::sleep_for(std::chrono::seconds(3));
    }

    // if were shutdown, return to perform shutdown
    if (shutdown_) {
      return;
    }

    LOG_INFO("successfully connected to [%s]", address_.c_str());
    connected_ = true;

    keepAlive();
  }

  bool handshake() {
    auto channel =
        grpc::CreateChannel(address_, grpc::InsecureChannelCredentials());
    stub_ = Svc::NewStub(channel);

    ctx_ = std::make_unique<ClientContext>();
    connect_stream_ = stub_->Connect(ctx_.get());

    ConnReq req;
    bool ok = connect_stream_->Write(req);

    return ok;
  }

  void keepAlive() {
    ConnResp resp;
    while (connect_stream_->Read(&resp) && !shutdown_) {
      CommandHandler(resp);

      ConnReq req;
      StatusHandler(req);

      connect_stream_->Write(req);
    }

    connected_ = false;
    connect_stream_->WritesDone();

    // if were not shutdown, we need to try to reconnect
    if (!shutdown_) {
      LOG_WARN("disconnected from the server, trying to reconnect...");
      connect();
    } else {
      LOG_INFO("disconnected from the server");
    }
  }

 protected:
  std::atomic<bool> shutdown_ = false;
  std::atomic<bool> connected_ = false;

  std::string address_;
  std::vector<std::string> cluster_addresses_;

  std::unique_ptr<ClientContext> ctx_ = nullptr;
  std::unique_ptr<SvcStub> stub_ = nullptr;
  std::unique_ptr<ConnStream> connect_stream_ = nullptr;
};

}  // namespace rpc
}  // namespace abeille

#endif  // ABEILLE_RPC_CLIENT_HPP_
