#ifndef ABEILLE_RAFT_LOG_H_
#define ABEILLE_RAFT_LOG_H_

#include <deque>
#include <string>
#include <mutex>

#include "common/rpc/proto/abeille.grpc.pb.h"
#include "common/utils/include/types.hpp"
#include "common/errors/include/errors.hpp"
#include "raft/config/include/config.hpp"

namespace abeille {
namespace raft {

// Can be changed from several threads
// Indexing starts with 1 !!!
class Log {
 public:
  typedef const Entry& EntryConstReference;
  typedef Entry& EntryReference;
  typedef Entry* EntryPointer;
  typedef error Status;

  Log() noexcept = default;
  ~Log() noexcept = default;

  // these are thread-safe ones
  Term GetTerm(Index idx = 0) const noexcept;
  Index LastIndex() const noexcept;
  Index StartIndex() const noexcept;
  // May throw exception if index == 0 || index > LastIndex()
  EntryConstReference operator[](Index pos) const;
  bool HasEntryWith(Index idx, Term term) const noexcept;

  // lock_guard
  size_t Purge(Index index) noexcept;
  void Append(EntryConstReference entry) noexcept;
  void Discard() noexcept;
  size_t DropBefore(Index idx) noexcept;
  void SetSnapshotIndex(Index idx) noexcept;

 private:
  // fast index acess & ability to pop from back and front
  std::deque<Entry> log_;
  Index snapshot_index_ = 0;
  std::mutex mutex_;
};

}  // namespace raft
}  // namespace abeille

#endif  // ABEILLE_RAFT_LOG_H_
