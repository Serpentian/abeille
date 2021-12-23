#include "user/include/commands.hpp"

#include <google/protobuf/util/json_util.h>

#include <filesystem>
#include <fstream>
#include <sstream>

#include "common/errors/include/errors.hpp"
#include "common/utils/include/convert.hpp"
#include "common/utils/include/logger.hpp"
#include "user/include/registry.hpp"
#include "user/include/task.hpp"
#include "user/proto/task.pb.h"

namespace abeille {
namespace user {
namespace commands {

using google::protobuf::util::JsonStringToMessage;

std::string UploadData(CLI::args_type args) {
  if (args.size() != 2) {
    return "invalid usage";
  }

  std::string filename = args[1];
  error err = uploadData(filename);
  if (!err.ok()) {
    return err.what();
  }

  return "successfully uploaded data";
}

std::string UploadDataDirectory(CLI::args_type args) {
  std::string dirpath = Registry::Instance().task_data_dir;
  if (args.size() > 1) {
    dirpath = args[1];
    if (!std::filesystem::is_directory(dirpath)) {
      return "expected path to a directory";
    }
  }

  std::filesystem::directory_iterator dir(dirpath);
  for (const auto &file : dir) {
    if (file.is_regular_file()) {
      error err = uploadData(file.path().filename());
      if (!err.ok()) {
        return err.what();
      }
    }
  }

  return "successfully uploaded data";
}

std::string Status(CLI::args_type args) {
  if (Registry::Instance().task_statuses.empty()) {
    return "no tasks were uploaded yet";
  }

  auto it = Registry::Instance().task_statuses.begin();
  auto end = Registry::Instance().task_statuses.end();

  std::stringstream sstream;
  while (it != end) {
    sstream << it->first << ": " << Registry::TaskStatusName[it->second];
    sstream << std::endl;
    ++it;
  }

  return sstream.str();
}

error uploadData(const std::string &filename) noexcept {
  std::string data;
  LOG_TRACE();
  error err = GetFileData(Registry::Instance().task_data_dir / filename, data);
  LOG_TRACE();
  if (!err.ok()) {
    return err;
  }

  Task::Data task_data;
  auto status = JsonStringToMessage(data, &task_data);
  if (!status.ok()) {
    return error(status.message().as_string());
  }

  err = Registry::Instance().user_client.UploadData(
      filename, task_data.SerializeAsString());
  if (!err.ok()) {
    return err;
  }

  return error();
}

}  // namespace commands
}  // namespace user
}  // namespace abeille
