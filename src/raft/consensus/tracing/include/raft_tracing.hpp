#ifndef ABEILLE_RAFT_TRACING_HPP_
#define ABEILLE_RAFT_TRACING_HPP_

#include <mutex>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <string>

#include "common/rpc/proto/abeille.pb.h"

struct tla_tracer;

namespace abeille {
namespace raft {

class RaftTracer {
public:
	explicit RaftTracer(uint64_t self_id) noexcept;
	~RaftTracer() noexcept;

	RaftTracer(const RaftTracer&) = delete;
	RaftTracer& operator=(const RaftTracer&) = delete;

	static std::string Server(uint64_t id);

	void SetCurrentTerm(uint64_t server_id, uint64_t term) noexcept;
	void SetStateFollower(uint64_t server_id) noexcept;
	void SetStateCandidate(uint64_t server_id) noexcept;
	void SetStateLeader(uint64_t server_id) noexcept;
	void SetVotedFor(uint64_t server_id, uint64_t voted_for) noexcept;  // 0 -> Nil
	void ResetVotesGranted(uint64_t server_id, uint64_t self_vote) noexcept;
	void AddGrantedVote(uint64_t server_id, uint64_t voter_id) noexcept;
	void SetNextIndex(uint64_t leader_id, uint64_t peer_id, uint64_t next_index) noexcept;
	void SetMatchIndex(uint64_t leader_id, uint64_t peer_id, uint64_t match_index) noexcept;
	void SetPendingResponse(uint64_t leader_id, uint64_t peer_id, bool value) noexcept;
	void SetCommitIndex(uint64_t server_id, uint64_t commit_index) noexcept;
	void IncrementElectionCtr() noexcept;

	void AddRequestVoteRequest(uint64_t source, uint64_t dest, uint64_t term,
			    uint64_t last_log_term, uint64_t last_log_index) noexcept;
	void RemoveRequestVoteRequest(uint64_t source, uint64_t dest, uint64_t term,
			       uint64_t last_log_term, uint64_t last_log_index) noexcept;
	void AddRequestVoteResponse(uint64_t source, uint64_t dest, uint64_t term,
			     bool granted) noexcept;
	void RemoveRequestVoteResponse(uint64_t source, uint64_t dest, uint64_t term,
				bool granted) noexcept;

	void AddAppendEntriesRequest(uint64_t source, uint64_t dest, uint64_t term,
			      uint64_t prev_log_index, uint64_t prev_log_term,
			      const Entry* entry_or_null,
			      uint64_t leader_commit) noexcept;
	void RemoveAppendEntriesRequest(uint64_t source, uint64_t dest, uint64_t term,
				 uint64_t prev_log_index, uint64_t prev_log_term,
				 const Entry* entry_or_null,
				 uint64_t leader_commit) noexcept;
	void AddAppendEntriesResponse(uint64_t source, uint64_t dest, uint64_t term,
			       bool success, uint64_t match_index) noexcept;
	void RemoveAppendEntriesResponse(uint64_t source, uint64_t dest, uint64_t term,
				  bool success, uint64_t match_index) noexcept;

	int64_t LogEvent(const char* event_name,
		  std::initializer_list<std::string> event_args = {}) noexcept;

private:
	struct Impl;
	std::unique_ptr<Impl> impl_;
};

}  // namespace raft
}  // namespace abeille

#endif  // ABEILLE_RAFT_TRACING_HPP_

