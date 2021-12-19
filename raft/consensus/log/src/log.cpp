#include "raft/consensus/log/include/log.hpp"

#include <fstream>

#include "common/utils/include/logger.hpp"

namespace abeille {
namespace raft {

// ---------------------- Getters ----------------------------//

Index Log::LastIndex() const noexcept {
  // std::lock_guard<std::mutex> lck(mutex_);
  if (log_.empty()) {
    return StartIndex() - 1;
  }

  return log_.size() + StartIndex() - 1;
}

Index Log::StartIndex() const noexcept {
  // std::lock_guard<std::mutex> lck(mutex_);
  return start_index_;
}

Log::EntryConstReference Log::operator[](size_t pos) const {
  // std::lock_guard<std::mutex> lck(mutex_);
  return log_[pos - StartIndex()];
}

bool Log::HasEntryWith(Index idx, Term term) const noexcept {
  // std::lock_guard<std::mutex> lck(mutex_);
  if (idx < StartIndex() || idx > LastIndex()) {
    return false;
  }

  return log_[idx - 1].term() == term;
}

// ---------------------- Modifiers ----------------------------//

// These one cannot be commited and, consequently snapshoted
size_t Log::DropAfter(Index index) noexcept {
  std::lock_guard<std::mutex> lck(mutex_);
  size_t count = 0;
  /*
  for (Index i = StartIndex(); i < index; ++i, ++count) {
    log_.pop_back();
  }
  */
  while (LastIndex() != index) {
    log_.pop_back();
    ++count;
  }

  return count;
}

void Log::Append(Log::EntryConstReference entry) noexcept {
  std::lock_guard<std::mutex> lck(mutex_);
  log_.push_back(entry);
}

void Log::Discard() noexcept {
  std::lock_guard<std::mutex> lck(mutex_);
  log_.clear();
}

size_t Log::DropBefore(Index idx) noexcept {
  LOG_TRACE();
  std::lock_guard<std::mutex> lck(mutex_);

  if (log_.empty()) {
    start_index_ = idx;
    LOG_DEBUG("empty");
    return 0;
  }

  size_t count = 0;
  for (Index i = start_index_; i < idx; ++i, ++count) {
    if (!log_.empty()) {
      log_.pop_front();
    }
  }

  start_index_ = idx;

  return count;
}

}  // namespace raft
}  // namespace abeille
