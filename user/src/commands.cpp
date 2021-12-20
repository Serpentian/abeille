#include "user/include/commands.hpp"

#include <google/protobuf/util/json_util.h>

#include <exception>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "common/errors/include/errors.hpp"
#include "common/utils/include/logger.hpp"
#include "user/include/registry.hpp"
#include "user/include/task.hpp"
#include "user/model/proto/task.pb.h"

namespace abeille {
namespace user {
namespace commands {

using google::protobuf::util::JsonStringToMessage;

Wrapper::Wrapper() noexcept {
  handlers = {{"ud", UploadData}, {"status", Status}};
  helper = {{"ud <filepath>",
             "uploads data from the <filepath> to abeille (json format with "
             "accordance to the proto file)"},
            {"status", "prints current status of all tasks"}};
}

std::string UploadData(CLI::args_type args) {
  if (args.size() != 2) {
    return "invalid usage";
  }

  // try to open the provided file
  std::string filepath = args[1];
  std::ifstream file(filepath);
  if (!file.good()) {
    return "failed to open the file";
  }

  // get the string representation of the file
  std::stringstream input;
  input << file.rdbuf();

  // and convert it into the proto message
  Task::Data task_data;
  auto status = JsonStringToMessage(input.str(), &task_data);
  if (!status.ok()) {
    return status.message().as_string();
  }

  std::ifstream lib_file(SHARED_LIBRARY_FILEPATH);
  if (!lib_file.good()) {
    return "failed to open the lib file";
  }
  std::stringstream lib_stream;
  lib_stream << lib_file.rdbuf();

  error err =
      Wrapper::user_client.UploadData(task_data, filepath, lib_stream.str());
  if (!err.ok()) {
    return err.what();
  }

  return "successfully uploaded the data";
}

std::string Status(CLI::args_type args) {
  if (Registry::Instance().task_results.empty()) {
    return "no tasks were uploaded yet";
  }

  auto it = Registry::Instance().task_results.begin();
  auto end = Registry::Instance().task_results.end();

  std::stringstream sstream;
  while (it != end) {
    sstream << it->first << ": " << TaskResultAsString(it->second) << std::endl;
    ++it;
  }

  return sstream.str();
}

}  // namespace commands
}  // namespace user
}  // namespace abeille
