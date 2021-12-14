#ifndef ABEILLE_RAFT_LOG_H_
#define ABEILLE_RAFT_LOG_H_

#include <string>
#include <deque>

#include "common/rpc/proto/abeille.grpc.pb.h"
#include "common/utils/include/types.hpp"

namespace abeille {
namespace raft {

// FIXME: refactor to sigleton

// Indexing starts with 1 !!!
class Log {
 public:
  typedef std::deque<Entry>::iterator iterator;
  typedef std::deque<Entry>::const_iterator const_iterator;
  typedef const Entry& EntryConstReference;
  typedef Entry& EntryReference;
  typedef Entry* EntryPointer;

  Log() noexcept = default;
  // explicit Log(const std::string& storage_dir);
  ~Log() noexcept = default;

  // Purge removes all entries with index greater than the provided one and
  // returns their amount
  size_t Purge(Index index) noexcept;

  // Append appends an entry to log
  void Append(EntryConstReference entry) noexcept;

  // LastTerm returns last registered term/index in the log
  Term LastTerm() const noexcept;
  Index LastIndex() const noexcept;

  // we need copy in order to input into grpc
  EntryPointer GetEntry(Index index) noexcept;

  iterator begin() noexcept;
  const_iterator cbegin() const noexcept;
  iterator end() noexcept;
  const_iterator cend() const noexcept;

  EntryReference operator[](Index pos);
  EntryConstReference operator[](Index pos) const;

 private:
  // We need no invalidation of pointers for grpc & random acess
  std::deque<Entry> log_;
};

}  // namespace raft
}  // namespace abeille

#endif  // ABEILLE_RAFT_LOG_H_
