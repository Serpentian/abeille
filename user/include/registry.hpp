#ifndef ABEILLE_USER_REGISTRY_HPP_
#define ABEILLE_USER_REGISTRY_HPP_

#include <queue>
#include <string>
#include <unordered_map>

#include "common/rpc/proto/abeille.grpc.pb.h"

namespace abeille {
namespace user {

struct Registry {
  struct TaskDescription {
    std::string lib;
    std::string filename;
    Task::Data task_data;
  };

  static Registry &Instance() {
    static Registry instance;
    return instance;
  }

  std::queue<TaskDescription> task_descriptions;
  std::unordered_map<std::string, Task::Result> task_results;
};

}  // namespace user
}  // namespace abeille

#endif  // ABEILLE_USER_REGISTRY_HPP_
