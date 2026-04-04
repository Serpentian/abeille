#include "raft/consensus/tracing/include/raft_tracing.hpp"
#include "common/utils/include/convert.hpp"

#include <cstdlib>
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
	return cJSON_CreateNumber(static_cast<double>(value));
}

std::string server_to_string(uint64_t id) {
	return uint2address(id);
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
		cJSON_AddNumberToObject(
			value, "client_id", static_cast<double>(tid.client_id()));
	}

	return value;
}

cJSON* entry_json(const Entry& entry) {
	cJSON* obj = cJSON_CreateObject();
	if (!obj) {
		return nullptr;
	}

	cJSON_AddNumberToObject(obj, "term", static_cast<double>(entry.term()));
	cJSON* value = task_value_json(entry);
	if (value) {
		cJSON_AddItemToObject(obj, "value", value);
	}

	return obj;
}

void notify_raw(tla_tracer_t* tracer,
                std::mutex* tracer_mutex,
                const char* variable, cJSON* path,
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

	if (tracer_mutex) {
		std::lock_guard<std::mutex> guard(*tracer_mutex);
		tla_tracer_notify_change(tracer, variable, path, op, args);
	} else {
		tla_tracer_notify_change(tracer, variable, path, op, args);
	}

	/* Caller keeps ownership; tlac duplicates synchronously. */
	cJSON_Delete(path);
	cJSON_Delete(args);
}

void update_server_value(tla_tracer_t* tracer, std::mutex* tracer_mutex,
			 const char* variable,
			 uint64_t server_id, cJSON* value) {
	cJSON* path = cJSON_CreateArray();
	cJSON* args = cJSON_CreateArray();
	cJSON_AddItemToArray(path, make_string(server_to_string(server_id)));
	cJSON_AddItemToArray(args, value);
	notify_raw(tracer, tracer_mutex, variable, path, "Update", args);
}

void update_nested_server_value(tla_tracer_t* tracer, std::mutex* tracer_mutex,
				const char* variable,
				uint64_t server_id, uint64_t peer_id,
				cJSON* value) {
	cJSON* path = cJSON_CreateArray();
	cJSON* args = cJSON_CreateArray();
	cJSON_AddItemToArray(path, make_string(server_to_string(server_id)));
	cJSON_AddItemToArray(path, make_string(server_to_string(peer_id)));
	cJSON_AddItemToArray(args, value);
	notify_raw(tracer, tracer_mutex, variable, path, "Update", args);
}

void add_message_change(tla_tracer_t* tracer, std::mutex* tracer_mutex, const char* op, cJSON* message) {
	cJSON* args = cJSON_CreateArray();
	cJSON_AddItemToArray(args, message);
	notify_raw(tracer, tracer_mutex, "messages", nullptr, op, args);
}

cJSON* request_vote_request_json(uint64_t source, uint64_t dest, uint64_t term,
				 uint64_t last_log_term,
				 uint64_t last_log_index) {
	cJSON* msg = cJSON_CreateObject();
	if (!msg) {
		return nullptr;
	}

	cJSON_AddStringToObject(msg, "mtype", "RequestVoteRequest");
	cJSON_AddNumberToObject(msg, "mterm", static_cast<double>(term));
	cJSON_AddNumberToObject(
		msg, "mlastLogTerm", static_cast<double>(last_log_term));
	cJSON_AddNumberToObject(
		msg, "mlastLogIndex", static_cast<double>(last_log_index));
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
	cJSON_AddNumberToObject(msg, "mterm", static_cast<double>(term));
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
	cJSON_AddNumberToObject(msg, "mterm", static_cast<double>(term));
	cJSON_AddNumberToObject(
		msg, "mprevLogIndex", static_cast<double>(prev_log_index));
	cJSON_AddNumberToObject(
		msg, "mprevLogTerm", static_cast<double>(prev_log_term));
	cJSON* entries = cJSON_CreateArray();
	if (entry_or_null != nullptr) {
		cJSON* ent = entry_json(*entry_or_null);
		if (ent) {
			cJSON_AddItemToArray(entries, ent);
		}
	}
	cJSON_AddItemToObject(msg, "mentries", entries);
	cJSON_AddNumberToObject(
		msg, "mcommitIndex", static_cast<double>(leader_commit));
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
	cJSON_AddNumberToObject(msg, "mterm", static_cast<double>(term));
	cJSON_AddBoolToObject(msg, "msuccess", success ? 1 : 0);
	cJSON_AddNumberToObject(
		msg, "mmatchIndex", static_cast<double>(match_index));
	cJSON_AddStringToObject(msg, "msource", server_to_string(source).c_str());
	cJSON_AddStringToObject(msg, "mdest", server_to_string(dest).c_str());
	return msg;
}

}  // namespace

struct RaftTracer::Impl {
	explicit Impl(uint64_t id) noexcept : self_id(id) {}
	uint64_t self_id;
	tla_tracer_t* tracer = nullptr;
	std::mutex mutex;
};

RaftTracer::RaftTracer(uint64_t self_id) noexcept : impl_(new Impl(self_id)) {
	char trace_path[128];

	const char* trace_file = std::getenv("TLAC_TRACE_FILE");
	const char* trace_dir = std::getenv("TLAC_TRACE_DIR");
	const char* clock_file = std::getenv("TLAC_CLOCK_FILE");
	char clock_path[256];

	if (trace_file != nullptr && trace_file[0] != '\0') {
		std::snprintf(trace_path, sizeof(trace_path), "%s", trace_file);
	} else if (trace_dir != nullptr && trace_dir[0] != '\0') {
		std::snprintf(trace_path, sizeof(trace_path), "%s/raft-%s.ndjson",
		trace_dir, server_to_string(self_id).c_str());
	} else {
		std::snprintf(trace_path, sizeof(trace_path), "tools/data/raft-%s.ndjson",
		server_to_string(self_id).c_str());
	}

	if (clock_file != nullptr && clock_file[0] != '\0') {
		std::snprintf(clock_path, sizeof(clock_path), "%s", clock_file);
	} else if (trace_dir != nullptr && trace_dir[0] != '\0') {
		std::snprintf(clock_path, sizeof(clock_path), "%s/abeille-raft.clock",
		trace_dir);
	} else {
		std::snprintf(clock_path, sizeof(clock_path), "tools/data/abeille-raft.clock");
	}

	tlac_clock_t* clock = file_clock_create(clock_path, nullptr);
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
	update_server_value(impl_->tracer, &impl_->mutex, "currentTerm",
			    server_id, make_u64(term));
}

void RaftTracer::SetStateFollower(uint64_t server_id) noexcept {
	update_server_value(impl_->tracer, &impl_->mutex, "state", server_id,
			    make_string(state_name_follower()));
}

void RaftTracer::SetStateCandidate(uint64_t server_id) noexcept {
	update_server_value(impl_->tracer, &impl_->mutex, "state", server_id,
			make_string(state_name_candidate()));
}

void RaftTracer::SetStateLeader(uint64_t server_id) noexcept {
	update_server_value(impl_->tracer, &impl_->mutex, "state", server_id,
			make_string(state_name_leader()));
}

void RaftTracer::SetVotedFor(uint64_t server_id, uint64_t voted_for) noexcept {
	update_server_value(impl_->tracer, &impl_->mutex, "votedFor", server_id,
			make_server_or_nil(voted_for));
}

void RaftTracer::ResetVotesGranted(uint64_t server_id,
				   uint64_t self_vote) noexcept {
	cJSON* path = cJSON_CreateArray();
	cJSON* args = cJSON_CreateArray();
	cJSON_AddItemToArray(path, make_string(server_to_string(server_id)));
	notify_raw(impl_->tracer, &impl_->mutex, "votesGranted", path, "Clear", args);

	path = cJSON_CreateArray();
	args = cJSON_CreateArray();
	cJSON* values = cJSON_CreateArray();
	cJSON_AddItemToArray(path, make_string(server_to_string(server_id)));
	cJSON_AddItemToArray(values, make_string(server_to_string(self_vote)));
	cJSON_AddItemToArray(args, values);
	// WTF is that?
	notify_raw(impl_->tracer, &impl_->mutex, "votesGranted", path,
		   "ResetTo", args);
}

void RaftTracer::AddGrantedVote(uint64_t server_id, uint64_t voter_id) noexcept {
	cJSON* path = cJSON_CreateArray();
	cJSON* args = cJSON_CreateArray();
	cJSON_AddItemToArray(path, make_string(server_to_string(server_id)));
	cJSON_AddItemToArray(args, make_string(server_to_string(voter_id)));
	notify_raw(impl_->tracer, &impl_->mutex, "votesGranted", path,
		   "AddElement", args);
}

void RaftTracer::SetNextIndex(uint64_t leader_id, uint64_t peer_id,
			      uint64_t next_index) noexcept {
	update_nested_server_value(impl_->tracer, &impl_->mutex, "nextIndex",
			    leader_id, peer_id, make_u64(next_index));
}

void RaftTracer::SetMatchIndex(uint64_t leader_id, uint64_t peer_id,
			       uint64_t match_index) noexcept {
	update_nested_server_value(impl_->tracer, &impl_->mutex, "matchIndex",
			    leader_id, peer_id, make_u64(match_index));
}

void RaftTracer::SetPendingResponse(uint64_t leader_id, uint64_t peer_id,
				    bool value) noexcept {
	update_nested_server_value(impl_->tracer, &impl_->mutex,
			    "pendingResponse", leader_id, peer_id,
			    make_bool(value));
}

void RaftTracer::SetCommitIndex(uint64_t server_id,
				uint64_t commit_index) noexcept {
	update_server_value(impl_->tracer, &impl_->mutex, "commitIndex",
		     server_id, make_u64(commit_index));
}

void RaftTracer::IncrementElectionCtr() noexcept {
	cJSON* args = cJSON_CreateArray();
	cJSON_AddItemToArray(args, make_u64(1));
	notify_raw(impl_->tracer, &impl_->mutex, "electionCtr",
		   nullptr, "Add", args);
}

void RaftTracer::AddRequestVoteRequest(uint64_t source, uint64_t dest,
				       uint64_t term, uint64_t last_log_term,
				       uint64_t last_log_index) noexcept {
	add_message_change(impl_->tracer, &impl_->mutex, "AddElementToBag",
		    request_vote_request_json(source, dest, term,
				last_log_term, last_log_index));
}

void RaftTracer::RemoveRequestVoteRequest(uint64_t source, uint64_t dest,
					  uint64_t term,
					  uint64_t last_log_term,
					  uint64_t last_log_index) noexcept {
	add_message_change(impl_->tracer, &impl_->mutex, "RemoveElementFromBag",
		    request_vote_request_json(source, dest, term,
				last_log_term, last_log_index));
}

void RaftTracer::AddRequestVoteResponse(uint64_t source, uint64_t dest,
					uint64_t term, bool granted) noexcept {
	add_message_change(impl_->tracer, &impl_->mutex, "AddElementToBag",
		    request_vote_response_json(source, dest, term, granted));
}

void RaftTracer::RemoveRequestVoteResponse(uint64_t source, uint64_t dest,
					   uint64_t term, bool granted) noexcept {
	add_message_change(impl_->tracer, &impl_->mutex, "RemoveElementFromBag",
		    request_vote_response_json(source, dest, term, granted));
}

void RaftTracer::AddAppendEntriesRequest(uint64_t source, uint64_t dest,
					 uint64_t term,
					 uint64_t prev_log_index,
					 uint64_t prev_log_term,
					 const Entry* entry_or_null,
					 uint64_t leader_commit) noexcept {
	add_message_change(
		impl_->tracer, &impl_->mutex, "AddElementToBag",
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
		impl_->tracer, &impl_->mutex, "RemoveElementFromBag",
		append_entries_request_json(source, dest, term, prev_log_index,
			      prev_log_term, entry_or_null, leader_commit));
}

void RaftTracer::AddAppendEntriesResponse(uint64_t source, uint64_t dest,
					  uint64_t term, bool success,
					  uint64_t match_index) noexcept {
	add_message_change(impl_->tracer, &impl_->mutex, "AddElementToBag",
		    append_entries_response_json(source, dest, term, success,
				   match_index));
}

void RaftTracer::RemoveAppendEntriesResponse(uint64_t source, uint64_t dest,
					     uint64_t term, bool success,
					     uint64_t match_index) noexcept {
	add_message_change(impl_->tracer, &impl_->mutex, "RemoveElementFromBag",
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

