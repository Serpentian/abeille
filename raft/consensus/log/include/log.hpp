#ifndef ABEILLE_RAFT_LOG_H_
#define ABEILLE_RAFT_LOG_H_

#include <condition_variable>
#include <deque>
#include <string>
#include <thread>

#include "common/rpc/proto/abeille.grpc.pb.h"
#include "common/utils/include/types.hpp"
#include "common/errors/include/errors.hpp"
#include "raft/config/include/config.hpp"

namespace abeille {
namespace raft {

// Indexing starts with 1 !!!
class Log {
 public:
  typedef const Entry& EntryConstReference;
  typedef Entry& EntryReference;
  typedef Entry* EntryPointer;
  typedef error Status;

  Log() noexcept = default;
  ~Log() noexcept = default;

  // All gettters are const in order to be thread safe
  Term LastTerm() const noexcept;
  Index LastIndex() const noexcept;
  // May throw exception if index == 0 || index > LastIndex()
  EntryConstReference operator[](Index pos) const;

  // Launch/shutdown snaphot if needed
  void Init(std::unique_ptr<Snapshot>&& snapshot) noexcept;
  void Run() noexcept;
  void Shutdown() noexcept;

  // Thread safe ones
  size_t Purge(Index index) noexcept;
  void SetCommitIndex(Index idx) noexcept;
  void Append(EntryConstReference entry) noexcept;

 private:
  void snapshotThreadMain() noexcept;
  Status snapshot() noexcept;

  // we need fastest access by index
  std::vector<Entry> log_;

  // Snaphoting
  std::thread snapshot_thread_;
  bool exiting_ = false;
  Index snapshoted_index_ = 0;
  Config& config_ = Config::GetInstance();

  // Commit idx updating
  Index commit_index_ = 0;
  std::mutex mutex_;
  std::condition_variable log_state_changed_;
};

}  // namespace raft
}  // namespace abeille

#endif  // ABEILLE_RAFT_LOG_H_
