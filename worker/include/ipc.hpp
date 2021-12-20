#ifndef ABEILLE_WORKER_IPC_HPP_
#define ABEILLE_WORKER_IPC_HPP_

#include "common/errors/include/errors.hpp"
#include "common/utils/include/types.hpp"
#include "worker/include/fd.hpp"
#include "worker/model/proto/ipc.pb.h"

using IPC::Request;
using namespace abeille::worker::fd;

enum class IPCCommand { GetExecutorsPipe };

namespace abeille {
namespace worker {

enum class IPCCommand { GetExecutorsPipe };

class IPC {
 public:
  static IPC &Instance() {
    static IPC instance;
    return instance;
  }

  ~IPC() noexcept;

  error Run();
  void Shutdown() noexcept;

  error ProcessTask(const Request &request, Bytes &response);

 private:
  error runManagerJob();

  error createMayfly();
  error runMayflyJob();
  error processTaskData(uint64_t user_id, const Bytes &task_data,
                        Bytes &task_result) const;

 private:
  BidirectionalPipes stream_;
  BidirectionalPipes mayfly_stream_;

  bool shutdown_ = false;
};

}  // namespace worker
}  // namespace abeille

#endif  // ABEILLE_WORKER_IPC_HPP_
