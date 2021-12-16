#include "worker/include/worker_client.hpp"

#include <fstream>

#include "common/utils/include/convert.hpp"
#include "common/utils/include/logger.hpp"
#include "worker/include/libs_registry.hpp"
#include "worker/model/proto/ipc.pb.h"

using grpc::ClientContext;
using grpc::Status;
using IPC::Request;

namespace abeille {
namespace worker {

void Client::CommandHandler(const ConnResp &resp) {
  switch (resp.command()) {
    case WORKER_COMMAND_REDIRECT:
      handleCommandRedirect(resp);
      break;
    case WORKER_COMMAND_ASSIGN:
      handleCommandAssign(resp);
      break;
    case WORKER_COMMAND_PROCESS:
      handleCommandProcess(resp);
      break;
    default:
      break;
  }
}

void Client::handleCommandAssign(const ConnResp &resp) {
  if (resp.task_id().client_id() == 0) {
    LOG_ERROR("client id is zero");
    return;
  }

  status_ = WORKER_STATUS_BUSY;
  LOG_INFO("got assigned [%s] task", resp.task_id().filename().c_str());
}

void Client::handleCommandProcess(const ConnResp &resp) {
  if (resp.task_data().empty()) {
    LOG_ERROR("empty task data");
    return;
  }

  error err = LibsRegistry::Instance().SaveLibrary(resp.task_id().client_id(), resp.lib());
  if (!err.ok()) {
    LOG_ERROR("%s", err.what().c_str());
  }

  std::thread(&Client::processTaskData, this, resp.task_id(), resp.task_data()).detach();
}

void Client::handleCommandRedirect(const ConnResp &resp) {
  connected_ = false;
  leader_id_ = resp.leader_id();
  address_ = uint2address(resp.leader_id());
  LOG_INFO("got redirected to the [%s]", address_.c_str());
  connect();
}

void Client::StatusHandler(ConnReq &req) {
  if (!task_states_.empty()) {
    status_ = WORKER_STATUS_COMPLETED;
  }

  req.set_status(status_);
  switch (status_) {
    case WORKER_STATUS_COMPLETED:
      handleStatusCompleted(req);
      break;
    default:
      break;
  }
  status_ = WORKER_STATUS_IDLE;
}

void Client::handleStatusCompleted(ConnReq &req) {
  auto &task_state = task_states_.front();
  LOG_DEBUG("completed [%s] from [%s]", task_state.task_id().filename().c_str(),
            uint2address(task_state.task_id().client_id()).c_str());
  req.set_allocated_task_state(new TaskState(std::move(task_state)));
  task_states_.pop();
}

void Client::processTaskData(const TaskID &task_id, const Bytes &task_data) {
  Request req;
  req.set_user_id(task_id.client_id());
  req.set_data(task_data);

  Bytes task_result;
  LOG_INFO("process task data via IPC...");
  error err = IPC::Instance().ProcessTask(req, task_result);
  if (!err.ok()) {
    LOG_ERROR("%s", err.what().c_str());
  }

  TaskState task_state;
  task_state.set_allocated_task_id(new TaskID(task_id));
  task_state.set_task_result(task_result);
  task_states_.push(task_state);
  LOG_INFO("finished processing task data via IPC...");
}

}  // namespace worker
}  // namespace abeille
