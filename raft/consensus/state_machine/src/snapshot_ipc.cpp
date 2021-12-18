#include "raft/consensus/state_machine/include/snapshot_ipc.hpp"

#include <cstring>
#include <system_error>

#include "common/utils/include/logger.hpp"

namespace abeille {
namespace raft {

SnapshotIPC::SnapshotIPC() {
  if ((msgqid = msgget(IPC_PRIVATE, IPC_CREAT | 0660)) == -1) {
    throw std::system_error(errno, std::generic_category(),
                            std::strerror(errno));
  }
}

SnapshotIPC::Status SnapshotIPC::SendIndex(Index idx) noexcept {
  auto failure = Status(Status::Code::FAILURE);
  if (msgqid == -1) {
    LOG_ERROR("No message queue was created");
    return failure;
  }

  auto index = std::to_string(idx);
  Message msg = {1, {*index.c_str()}};

  if (msgsnd(msgqid, &msg, strlen(msg.text + 1), 0) == -1) {
    LOG_ERROR("Error while sending IPC message from fork");
    return failure;
  }

  return Status();
}

Index SnapshotIPC::GetIndex() noexcept {
  Index index = 0;
  if (msgqid == -1) {
    LOG_ERROR("No message queue was created");
    return index;
  }

  // if not in queue the calling thread will return immediately
  Message msg = {1, ""};
  if (msgrcv(msgqid, &msg, MAX_SEND_SIZE, 1, -1) == -1) {
    return index;
  }

  index = std::stoll(msg.text);
  return index;
}

}  // namespace raft
}  // namespace abeille
