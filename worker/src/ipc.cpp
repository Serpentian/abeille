#include "worker/include/ipc.hpp"

#include <sys/socket.h>

#include <thread>

#include "common/rpc/proto/abeille.pb.h"
#include "common/utils/include/convert.hpp"
#include "common/utils/include/logger.hpp"
#include "worker/include/abstract_task.hpp"
#include "worker/include/dlfcn_wrapper.hpp"
#include "worker/include/libs_registry.hpp"

namespace abeille {
namespace worker {

IPC::~IPC() noexcept {
  if (!shutdown_) {
    Shutdown();
  }
}

error IPC::Run() {
  // create socket pair (pipe)
  // it will be used for forwarding mayflies' file descriptors
  if (socketpair(PF_UNIX, SOCK_DGRAM, 0, socket_pipe_) < 0) {
    return error("socketpair failed");
  }

  error err = stream_.CreatePipes();
  if (!err.ok()) {
    return err;
  }

  pid_t pid = fork();
  if (pid == -1) {
    return error("failed to fork");
  } else if (pid == 0) {
    CloseWriteChannel(stream_.req);
    CloseReadChannel(stream_.resp);

    err = runManagerJob();
    if (!err.ok()) {
      LOG_ERROR(err);
    }

    CloseReadChannel(stream_.req);
    CloseWriteChannel(stream_.resp);

    exit(0);
  }

  CloseWriteChannel(stream_.resp);
  CloseReadChannel(stream_.req);

  return error();
}

void IPC::Shutdown() noexcept { shutdown_ = true; }

error IPC::ProcessTask(const Request &request, Bytes &response) {
  error err = WritePODToChannel(GetWriteChannel(stream_.req), IPCCommand::GetExecutorsPipe);
  if (!err.ok()) {
    return err;
  }

  int fd = ReceiveFD(GetReadChannel(socket_pipe_));
  std::string message = request.SerializeAsString();
  err = WriteToChannel(fd, message);
  if (!err.ok()) {
    return err;
  }

  err = ReadFromChannel(GetReadChannel(stream_.resp), response);
  if (!err.ok()) {
    return err;
  }

  return error();
}

error IPC::runManagerJob() {
  IPCCommand command;
  int read_channel = GetReadChannel(stream_.req);
  while (!shutdown_ && ReadPODFromChannel(read_channel, command).ok()) {
    if (command == IPCCommand::GetExecutorsPipe) {
      error err = mayfly_stream_.CreatePipes();
      if (!err.ok()) {
        return err;
      }

      SendFD(GetWriteChannel(socket_pipe_), GetWriteChannel(mayfly_stream_.req));

      err = createMayfly();
      if (!err.ok()) {
        LOG_ERROR(err);
      }
    }
  }

  return error();
}

error IPC::createMayfly() {
  pid_t pid = fork();
  if (pid == -1) {
    return error("failed to fork");
  } else if (pid == 0) {
    CloseWriteChannel(mayfly_stream_.req);
    CloseReadChannel(mayfly_stream_.resp);

    error err = runMayflyJob();
    if (!err.ok()) {
      LOG_ERROR(err);
    }

    CloseReadChannel(mayfly_stream_.req);
    CloseWriteChannel(mayfly_stream_.resp);

    exit(0);
  }

  mayfly_stream_.ClosePipes();

  return error();
}

error IPC::runMayflyJob() {
  std::string message;
  error err = ReadFromChannel(GetReadChannel(mayfly_stream_.req), message);
  if (!err.ok()) {
    return err;
  }

  Request req;
  req.ParseFromString(message);

  Bytes task_result;
  err = processTaskData(req.user_id(), req.data(), task_result);
  if (!err.ok()) {
    return err;
  }

  LOG_DEBUG("writing response");
  err = WriteToChannel(GetWriteChannel(stream_.resp), task_result);
  if (!err.ok()) {
    return err;
  }

  return error();
}

error IPC::processTaskData(uint64_t user_id, const Bytes &task_data, Bytes &task_result) const {
  std::string filepath = LibsRegistry::Instance().GetFilepath(user_id);

  DLFCNWrapper dw(filepath, RTLD_LAZY);
  if (!dw.ok()) {
    return error("failed to get the handle");
  }

  auto func_ptr = dw.GetAddress(ProcessAbstractTaskDataFuncName);
  if (func_ptr == nullptr) {
    return error("failed to find the symbol");
  }

  auto func = (decltype(&ProcessAbstractTaskData))func_ptr;
  error err = func(task_data, task_result);
  if (!err.ok()) {
    return err;
  }

  LOG_INFO("successfully processed the task");

  return error();
}

}  // namespace worker
}  // namespace abeille
