#include <google/protobuf/util/json_util.h>

#include <atomic>
#include <csignal>
#include <string>

#include "common/client_config/include/client_config.hpp"
#include "common/utils/include/cli.hpp"
#include "linenoise.hpp"
#include "user/include/commands.hpp"
#include "user/include/user_client.hpp"

using abeille::cli::CLI;
using abeille::common::ClientConfig;
using abeille::user::Client;

// ud user/data/test.json

std::atomic<bool> shutdown = false;
abeille::user::commands::Wrapper wrapper;

void onShutdown() { wrapper.user_client.Shutdown(); }

void RunCLI() {
  CLI cli(wrapper.handlers, wrapper.helper);

  std::string line;
  while (!shutdown && !linenoise::Readline("abeille> ", line)) {
    bool exit = cli.Process(line);
    if (exit) {
      break;
    }
    linenoise::AddHistory(line.c_str());
  }

  if (!shutdown) {
    shutdown = true;
  }
}

void signalHandler(int signal) { shutdown = true; }

void listenShutdown() {
  while (!shutdown) {
    std::this_thread::sleep_for(std::chrono::seconds(2));
  }
  onShutdown();
}

int main(int argc, char *argv[]) {
  if (argc != 3) {
    std::cout << "expected [config path] and [data dir path]" << std::endl;
    return -1;
  }

  std::string config_path = argv[1];
  error err = ClientConfig::Instance().Init(config_path);
  if (!err.ok()) {
    std::cout << err.what() << std::endl;
    return -1;
  }

  err = wrapper.user_client.SetClusterAddresses(ClientConfig::Instance().cluster_addresses);
  if (!err.ok()) {
    std::cout << err.what() << std::endl;
    return -1;
  }

  std::thread([&] {
    wrapper.user_client.Run();
    if (!shutdown) {
      RunCLI();
    }
  }).detach();

  std::signal(SIGINT, signalHandler);
  std::thread(listenShutdown).join();

  return 0;
}
