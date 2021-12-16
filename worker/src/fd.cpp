#include "worker/include/fd.hpp"

#include <sys/socket.h>
#include <unistd.h>

#include <array>

#include "common/utils/include/logger.hpp"

namespace abeille {
namespace worker {
namespace fd {

error BidirectionalPipes::CreatePipes() noexcept {
  if (pipe(req) == -1) {
    return error("failed to create req pipe");
  }

  if (pipe(resp) == -1) {
    return error("failed to create resp pipe");
  }

  return error();
}

void BidirectionalPipes::ClosePipes() noexcept {
  close(req[0]);
  close(req[1]);
  close(resp[0]);
  close(resp[1]);
}

int GetReadChannel(int pipe[2]) noexcept { return pipe[0]; }
int GetWriteChannel(int pipe[2]) noexcept { return pipe[1]; }

void CloseReadChannel(int pipe[2]) noexcept { close(pipe[0]); }
void CloseWriteChannel(int pipe[2]) noexcept { close(pipe[1]); }

error ReadFromChannel(int channel, std::string &message) {
  std::array<char, BUFFER_SIZE> buffer;
  while (true) {
    ssize_t read_size = read(channel, buffer.data(), BUFFER_SIZE);
    if (read_size == -1) {
      return error("failed to read from the pipe");
    }

    message.append(buffer.data(), BUFFER_SIZE);

    if (read_size < BUFFER_SIZE) {
      break;
    }
  }

  return error();
}

error WriteToChannel(int channel, const std::string &message) {
  ssize_t write_size = write(channel, message.c_str(), message.size());
  if (write_size == -1) {
    return error("failed to write to the pipe");
  }

  if (write_size < message.size()) {
    return error("partial write to the pipe");
  }

  return error();
}

int SendFD(int socket, int fd) {
  char cmsgbuf[CMSG_SPACE(sizeof(int))];

  char dummy = '$';
  struct iovec iov;
  iov.iov_base = &dummy;
  iov.iov_len = sizeof(dummy);

  struct msghdr msg;
  msg.msg_name = NULL;
  msg.msg_namelen = 0;
  msg.msg_iov = &iov;
  msg.msg_iovlen = 1;
  msg.msg_control = cmsgbuf;
  msg.msg_controllen = CMSG_LEN(sizeof(int));

  struct cmsghdr *cmsg = CMSG_FIRSTHDR(&msg);
  cmsg->cmsg_level = SOL_SOCKET;
  cmsg->cmsg_type = SCM_RIGHTS;
  cmsg->cmsg_len = CMSG_LEN(sizeof(int));

  (*(int *)CMSG_DATA(cmsg)) = fd;

  return sendmsg(socket, &msg, 0);
}

int ReceiveFD(int socket) {
  char cmsgbuf[CMSG_SPACE(sizeof(int))];

  struct iovec iov;
  char buf[1];
  iov.iov_base = buf;
  iov.iov_len = sizeof(buf);

  struct msghdr msg;
  msg.msg_name = 0;
  msg.msg_namelen = 0;
  msg.msg_iov = &iov;
  msg.msg_iovlen = 1;
  msg.msg_flags = 0;
  msg.msg_control = (caddr_t)cmsgbuf;
  msg.msg_controllen = sizeof(cmsgbuf);

  ssize_t len = recvmsg(socket, &msg, 0);
  if (len < 0) {
    LOG_ERROR("recvmsg failed: %s", strerror(errno));
    return -1;
  }

  if (len == 0) {
    LOG_ERROR("recvmsg failed: no data");
    return -1;
  }

  struct cmsghdr *cmsg = CMSG_FIRSTHDR(&msg);

  int fd;
  memmove(&fd, CMSG_DATA(cmsg), sizeof(int));

  return fd;
}

}  // namespace fd
}  // namespace worker
}  // namespace abeille
