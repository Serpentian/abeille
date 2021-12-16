#include <chrono>
#include <csignal>
#include <string>
#include <thread>
#include <vector>

#include "common/client_config/include/client_config.hpp"
#include "common/utils/include/convert.hpp"
#include "common/utils/include/logger.hpp"
#include "worker/include/ipc.hpp"
#include "worker/include/libs_registry.hpp"
#include "worker/include/worker_client.hpp"

using abeille::common::ClientConfig;
using abeille::worker::Client;

static constexpr const char LIBS_DIR_PATH[] = "worker/data/";

bool my_shutdown = false;
Client worker_client;

void onShutdown() { worker_client.Shutdown(); }

void signalHandler(int signal) { my_shutdown = true; }

void listenShutdown() {
  while (!my_shutdown) {
    std::this_thread::sleep_for(std::chrono::seconds(2));
  }
  onShutdown();
}

int main(int argc, char *argv[]) {
  if (argc != 2) {
    std::cout << "expected [config path]" << std::endl;
    return -1;
  }

  abeille::worker::LibsRegistry::Instance().SetLibsDirPath(LIBS_DIR_PATH);
  error err = abeille::worker::IPC::Instance().Run();
  if (!err.ok()) {
    LOG_ERROR("%s", err.what().c_str());
    return -1;
  }

  std::string config_path = argv[1];
  err = ClientConfig::Instance().Init(config_path);
  if (!err.ok()) {
    std::cout << err.what() << std::endl;
    return -1;
  }

  err = worker_client.SetClusterAddresses(ClientConfig::Instance().cluster_addresses);
  if (!err.ok()) {
    std::cout << err.what() << std::endl;
    return -1;
  }

  std::thread([&] { worker_client.Run(); }).detach();

  std::signal(SIGINT, signalHandler);
  std::thread(listenShutdown).join();

  return 0;
}
