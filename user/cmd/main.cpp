#include <google/protobuf/util/json_util.h>

#include <csignal>
#include <string>

#include "common/utils/include/cli.hpp"
#include "linenoise.hpp"
#include "user/include/commands.hpp"
#include "user/include/registry.hpp"
#include "user/include/user_client.hpp"

using abeille::cli::CLI;
using abeille::user::Client;
using abeille::user::Registry;

bool shutdown = false;

void onShutdown() {
  Registry::Instance().user_client.Shutdown();
}

void RunCLI() {
  CLI cli(abeille::user::commands::handlers, abeille::user::commands::helpers);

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

void signalHandler(int signal) {
  shutdown = true;
}

void listenShutdown() {
  while (!shutdown) {
    std::this_thread::sleep_for(std::chrono::seconds(2));
  }
  onShutdown();
}

int main(int argc, char *argv[]) {
  if (argc != 3) {
    std::cout << "usage: [user config path], [client config path]" << std::endl;
    return -1;
  }

  std::string user_config_path = argv[1];
  error err = Registry::Instance().Init(user_config_path);
  if (!err.ok()) {
    std::cout << err.what() << std::endl;
    return -1;
  }

  std::string client_config_path = argv[2];
  err = Registry::Instance().user_client.Init(client_config_path);
  if (!err.ok()) {
    std::cout << err.what() << std::endl;
    return -1;
  }

  std::thread([&] {
    Registry::Instance().user_client.Run();
    if (!shutdown) {
      RunCLI();
    }
  }).detach();

  std::signal(SIGINT, signalHandler);
  std::thread(listenShutdown).join();

  return 0;
}
