#include "raft/consensus/tracing/include/raft_tracing.hpp"

#include <cstdio>
#include <string>
#include <utility>

extern "C" {
#include "cJSON.h"
#include "clock/file_clock.h"
#include "trace/tla_tracer.h"
}

namespace abeille {
namespace raft {

namespace {

cJSON* make_string(const std::string& value) {
	return cJSON_CreateString(value.c_str());
}

cJSON* make_bool(bool value) {
	return cJSON_CreateBool(value ? 1 : 0);
}

cJSON* make_u64(uint64_t value) {
	return cJSON_CreateString(std::to_string(value).c_str());
}

std::string server_to_string(uint64_t id) {
	return std::to_string(id);
}

cJSON* make_server_or_nil(uint64_t id) {
	if (id == 0) {
		return cJSON_CreateString("Nil");
	}
	return make_string(server_to_string(id));
}

const char* state_name_follower() { return "Follower"; }
const char* state_name_candidate() { return "Candidate"; }
const char* state_name_leader() { return "Leader"; }

cJSON* task_value_json(const Entry& entry) {
	cJSON* value = cJSON_CreateObject();
	if (!value) {
		return nullptr;
	}

	const char* command = "Unknown";
	if (entry.command() == RAFT_COMMAND_ADD) {
		command = "Add";
	} else if (entry.command() == RAFT_COMMAND_MOVE) {
		command = "Move";
	}

	cJSON_AddStringToObject(value, "command", command);
	if (entry.has_task_wrapper() && entry.task_wrapper().has_task_id()) {
		const auto& tid = entry.task_wrapper().task_id();
		cJSON_AddStringToObject(value, "filename", tid.filename().c_str());
		cJSON_AddStringToObject(
			value, "client_id", std::to_string(tid.client_id()).c_str());
	}

	return value;
}

cJSON* entry_json(const Entry& entry) {
	cJSON* obj = cJSON_CreateObject();
	if (!obj) {
		return nullptr;
	}

	cJSON_AddStringToObject(obj, "term", std::to_string(entry.term()).c_str());
	cJSON* value = task_value_json(entry);
	if (value) {
		cJSON_AddItemToObject(obj, "value", value);
	}

	return obj;
}

void notify_raw(tla_tracer_t* tracer, const char* variable, cJSON* path,
		const char* op, cJSON* args) {
	if (!tracer || !variable || !op) {
		if (path) cJSON_Delete(path);
		if (args) cJSON_Delete(args);
		return;
	}

	if (!path) {
		path = cJSON_CreateArray();
	}
	if (!args) {
		args = cJSON_CreateArray();
	}

	tla_tracer_notify_change(tracer, variable, path, op, args);
	cJSON_Delete(path);
	cJSON_Delete(args);
}

void update_server_value(tla_tracer_t* tracer, const char* variable,
			 uint64_t server_id, cJSON* value) {
	cJSON* path = cJSON_CreateArray();
	cJSON* args = cJSON_CreateArray();
	cJSON_AddItemToArray(path, make_string(server_to_string(server_id)));
	cJSON_AddItemToArray(args, value);
	notify_raw(tracer, variable, path, "Update", args);
}

void update_nested_server_value(tla_tracer_t* tracer, const char* variable,
				uint64_t server_id, uint64_t peer_id,
				cJSON* value) {
	cJSON* path = cJSON_CreateArray();
	cJSON* args = cJSON_CreateArray();
	cJSON_AddItemToArray(path, make_string(server_to_string(server_id)));
	cJSON_AddItemToArray(path, make_string(server_to_string(peer_id)));
	cJSON_AddItemToArray(args, value);
	notify_raw(tracer, variable, path, "Update", args);
}

void add_message_change(tla_tracer_t* tracer, const char* op, cJSON* message) {
	cJSON* args = cJSON_CreateArray();
	cJSON_AddItemToArray(args, message);
	notify_raw(tracer, "messages", nullptr, op, args);
}

cJSON* request_vote_request_json(uint64_t source, uint64_t dest, uint64_t term,
				 uint64_t last_log_term,
				 uint64_t last_log_index) {
	cJSON* msg = cJSON_CreateObject();
	if (!msg) {
		return nullptr;
	}

	cJSON_AddStringToObject(msg, "mtype", "RequestVoteRequest");
	cJSON_AddStringToObject(msg, "mterm", std::to_string(term).c_str());
	cJSON_AddStringToObject(
		msg, "mlastLogTerm", std::to_string(last_log_term).c_str());
	cJSON_AddStringToObject(
		msg, "mlastLogIndex", std::to_string(last_log_index).c_str());
	cJSON_AddStringToObject(msg, "msource", server_to_string(source).c_str());
	cJSON_AddStringToObject(msg, "mdest", server_to_string(dest).c_str());
	return msg;
}

cJSON* request_vote_response_json(uint64_t source, uint64_t dest, uint64_t term,
				  bool granted) {
	cJSON* msg = cJSON_CreateObject();
	if (!msg) {
		return nullptr;
	}

	cJSON_AddStringToObject(msg, "mtype", "RequestVoteResponse");
	cJSON_AddStringToObject(msg, "mterm", std::to_string(term).c_str());
	cJSON_AddBoolToObject(msg, "mvoteGranted", granted ? 1 : 0);
	cJSON_AddStringToObject(msg, "msource", server_to_string(source).c_str());
	cJSON_AddStringToObject(msg, "mdest", server_to_string(dest).c_str());
	return msg;
}

cJSON* append_entries_request_json(uint64_t source, uint64_t dest, uint64_t term,
				   uint64_t prev_log_index,
				   uint64_t prev_log_term,
				   const Entry* entry_or_null,
				   uint64_t leader_commit) {
	cJSON* msg = cJSON_CreateObject();
	if (!msg) {
		return nullptr;
	}

	cJSON_AddStringToObject(msg, "mtype", "AppendEntriesRequest");
	cJSON_AddStringToObject(msg, "mterm", std::to_string(term).c_str());
	cJSON_AddStringToObject(
		msg, "mprevLogIndex", std::to_string(prev_log_index).c_str());
	cJSON_AddStringToObject(
		msg, "mprevLogTerm", std::to_string(prev_log_term).c_str());
	cJSON* entries = cJSON_CreateArray();
	if (entry_or_null != nullptr) {
		cJSON* ent = entry_json(*entry_or_null);
		if (ent) {
			cJSON_AddItemToArray(entries, ent);
		}
	}
	cJSON_AddItemToObject(msg, "mentries", entries);
	cJSON_AddStringToObject(
		msg, "mcommitIndex", std::to_string(leader_commit).c_str());
	cJSON_AddStringToObject(msg, "msource", server_to_string(source).c_str());
	cJSON_AddStringToObject(msg, "mdest", server_to_string(dest).c_str());
	return msg;
}

cJSON* append_entries_response_json(uint64_t source, uint64_t dest, uint64_t term,
				    bool success, uint64_t match_index) {
	cJSON* msg = cJSON_CreateObject();
	if (!msg) {
		return nullptr;
	}

	cJSON_AddStringToObject(msg, "mtype", "AppendEntriesResponse");
	cJSON_AddStringToObject(msg, "mterm", std::to_string(term).c_str());
	cJSON_AddBoolToObject(msg, "msuccess", success ? 1 : 0);
	cJSON_AddStringToObject(
		msg, "mmatchIndex", std::to_string(match_index).c_str());
	cJSON_AddStringToObject(msg, "msource", server_to_string(source).c_str());
	cJSON_AddStringToObject(msg, "mdest", server_to_string(dest).c_str());
	return msg;
}

}  // namespace

struct RaftTracer::Impl {
	explicit Impl(uint64_t id) noexcept : self_id(id) {}
	uint64_t self_id;
	tla_tracer_t* tracer = nullptr;
};

RaftTracer::RaftTracer(uint64_t self_id) noexcept : impl_(new Impl(self_id)) {
	char trace_path[128];
	std::snprintf(trace_path, sizeof(trace_path), "raft-%s.ndjson",
	       server_to_string(self_id).c_str());

	tlac_clock_t* clock = file_clock_create("abeille-raft.clock", nullptr);
	if (!clock) {
		return;
	}

	impl_->tracer = tla_tracer_create(trace_path, clock);
	if (!impl_->tracer) {
		clock_destroy(clock);
	}
}

RaftTracer::~RaftTracer() noexcept {
	if (impl_ && impl_->tracer) {
		tla_tracer_destroy(impl_->tracer);
		impl_->tracer = nullptr;
	}
}

std::string RaftTracer::Server(uint64_t id) {
	return server_to_string(id);
}

void RaftTracer::SetCurrentTerm(uint64_t server_id, uint64_t term) noexcept {
	update_server_value(impl_->tracer, "currentTerm", server_id, make_u64(term));
}

void RaftTracer::SetStateFollower(uint64_t server_id) noexcept {
	update_server_value(impl_->tracer, "state", server_id,
		     make_string(state_name_follower()));
}

void RaftTracer::SetStateCandidate(uint64_t server_id) noexcept {
	update_server_value(impl_->tracer, "state", server_id,
		     make_string(state_name_candidate()));
}

void RaftTracer::SetStateLeader(uint64_t server_id) noexcept {
	update_server_value(impl_->tracer, "state", server_id,
		     make_string(state_name_leader()));
}

void RaftTracer::SetVotedFor(uint64_t server_id, uint64_t voted_for) noexcept {
	update_server_value(impl_->tracer, "votedFor", server_id,
		     make_server_or_nil(voted_for));
}

void RaftTracer::ResetVotesGranted(uint64_t server_id,
				   uint64_t self_vote) noexcept {
	cJSON* path = cJSON_CreateArray();
	cJSON* args = cJSON_CreateArray();
	cJSON* values = cJSON_CreateArray();
	cJSON_AddItemToArray(path, make_string(server_to_string(server_id)));
	cJSON_AddItemToArray(values, make_string(server_to_string(self_vote)));
	cJSON_AddItemToArray(args, values);
	notify_raw(impl_->tracer, "votesGranted", path, "ResetTo", args);
}

void RaftTracer::AddGrantedVote(uint64_t server_id, uint64_t voter_id) noexcept {
	cJSON* path = cJSON_CreateArray();
	cJSON* args = cJSON_CreateArray();
	cJSON_AddItemToArray(path, make_string(server_to_string(server_id)));
	cJSON_AddItemToArray(args, make_string(server_to_string(voter_id)));
	notify_raw(impl_->tracer, "votesGranted", path, "Add", args);
}

void RaftTracer::SetNextIndex(uint64_t leader_id, uint64_t peer_id,
			      uint64_t next_index) noexcept {
	update_nested_server_value(impl_->tracer, "nextIndex", leader_id, peer_id,
			    make_u64(next_index));
}

void RaftTracer::SetMatchIndex(uint64_t leader_id, uint64_t peer_id,
			       uint64_t match_index) noexcept {
	update_nested_server_value(impl_->tracer, "matchIndex", leader_id, peer_id,
			    make_u64(match_index));
}

void RaftTracer::SetPendingResponse(uint64_t leader_id, uint64_t peer_id,
				    bool value) noexcept {
	update_nested_server_value(impl_->tracer, "pendingResponse", leader_id, peer_id,
			    make_bool(value));
}

void RaftTracer::SetCommitIndex(uint64_t server_id,
				uint64_t commit_index) noexcept {
	update_server_value(impl_->tracer, "commitIndex", server_id,
		     make_u64(commit_index));
}

void RaftTracer::IncrementElectionCtr() noexcept {
	cJSON* args = cJSON_CreateArray();
	cJSON_AddItemToArray(args, make_u64(1));
	notify_raw(impl_->tracer, "electionCtr", nullptr, "Increment", args);
}

void RaftTracer::AddRequestVoteRequest(uint64_t source, uint64_t dest,
				       uint64_t term, uint64_t last_log_term,
				       uint64_t last_log_index) noexcept {
	add_message_change(impl_->tracer, "Add",
		    request_vote_request_json(source, dest, term,
				last_log_term, last_log_index));
}

void RaftTracer::RemoveRequestVoteRequest(uint64_t source, uint64_t dest,
					  uint64_t term,
					  uint64_t last_log_term,
					  uint64_t last_log_index) noexcept {
	add_message_change(impl_->tracer, "Remove",
		    request_vote_request_json(source, dest, term,
				last_log_term, last_log_index));
}

void RaftTracer::AddRequestVoteResponse(uint64_t source, uint64_t dest,
					uint64_t term, bool granted) noexcept {
	add_message_change(impl_->tracer, "Add",
		    request_vote_response_json(source, dest, term, granted));
}

void RaftTracer::RemoveRequestVoteResponse(uint64_t source, uint64_t dest,
					   uint64_t term, bool granted) noexcept {
	add_message_change(impl_->tracer, "Remove",
		    request_vote_response_json(source, dest, term, granted));
}

void RaftTracer::AddAppendEntriesRequest(uint64_t source, uint64_t dest,
					 uint64_t term,
					 uint64_t prev_log_index,
					 uint64_t prev_log_term,
					 const Entry* entry_or_null,
					 uint64_t leader_commit) noexcept {
	add_message_change(
		impl_->tracer, "Add",
		append_entries_request_json(source, dest, term, prev_log_index,
			      prev_log_term, entry_or_null, leader_commit));
}

void RaftTracer::RemoveAppendEntriesRequest(uint64_t source, uint64_t dest,
					    uint64_t term,
					    uint64_t prev_log_index,
					    uint64_t prev_log_term,
					    const Entry* entry_or_null,
					    uint64_t leader_commit) noexcept {
	add_message_change(
		impl_->tracer, "Remove",
		append_entries_request_json(source, dest, term, prev_log_index,
			      prev_log_term, entry_or_null, leader_commit));
}

void RaftTracer::AddAppendEntriesResponse(uint64_t source, uint64_t dest,
					  uint64_t term, bool success,
					  uint64_t match_index) noexcept {
	add_message_change(impl_->tracer, "Add",
		    append_entries_response_json(source, dest, term, success,
				   match_index));
}

void RaftTracer::RemoveAppendEntriesResponse(uint64_t source, uint64_t dest,
					     uint64_t term, bool success,
					     uint64_t match_index) noexcept {
	add_message_change(impl_->tracer, "Remove",
		    append_entries_response_json(source, dest, term, success,
				   match_index));
}

int64_t RaftTracer::LogEvent(
	const char* event_name,
	std::initializer_list<std::string> event_args) noexcept {
	if (!impl_->tracer) {
		return -1;
	}

	cJSON* args = cJSON_CreateArray();
	for (const auto& arg : event_args) {
		cJSON_AddItemToArray(args, cJSON_CreateString(arg.c_str()));
	}
	int64_t rc = tla_tracer_log(impl_->tracer, event_name, args, 0, "");
	cJSON_Delete(args);
	return rc;
}

}  // namespace raft
}  // namespace abeille

