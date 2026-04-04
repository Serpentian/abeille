----------------------------- MODULE RaftTrace -----------------------------
(***************************************************************************)
(* Trace spec that refines Raft                                            *)
(***************************************************************************)

EXTENDS TLC, Sequences, SequencesExt, Naturals, FiniteSets, Bags, Json,
        Raft, TVOperators, TraceSpec

\* -------------------------------------------------------------------------
\* Constants overridden from config / wrapper constants

TraceNil == "Nil"

TraceServer ==
    ToSet(Config[1].Server)

TraceValue ==
    ToSet(Config[1].Value)

TraceFollower == "Follower"
TraceCandidate == "Candidate"
TraceLeader == "Leader"

TraceRequestVoteRequest == "RequestVoteRequest"
TraceRequestVoteResponse == "RequestVoteResponse"
TraceAppendEntriesRequest == "AppendEntriesRequest"
TraceAppendEntriesResponse == "AppendEntriesResponse"

TraceEqualTerm == "EqualTerm"
TraceLessOrEqualTerm == "LessOrEqualTerm"

TraceMaxElections ==
    Config[1].MaxElections

TraceMaxRestarts ==
    Config[1].MaxRestarts

\* -------------------------------------------------------------------------
\* Defaults for TVOperators / generic helpers

RaftDefault(varName) ==
    CASE varName = "messages" ->
            [m \in {} |-> 0]
    []   varName = "acked" ->
            [v \in Value |-> Nil]
    []   varName = "electionCtr" ->
            0
    []   varName = "restartCtr" ->
            0
    []   varName = "currentTerm" ->
            [i \in Server |-> 1]
    []   varName = "state" ->
            [i \in Server |-> Follower]
    []   varName = "votedFor" ->
            [i \in Server |-> Nil]
    []   varName = "log" ->
            [i \in Server |-> <<>>]
    []   varName = "commitIndex" ->
            [i \in Server |-> 0]
    []   varName = "votesGranted" ->
            [i \in Server |-> {}]
    []   varName = "nextIndex" ->
            [i \in Server |-> [j \in Server |-> 1]]
    []   varName = "matchIndex" ->
            [i \in Server |-> [j \in Server |-> 0]]
    []   varName = "pendingResponse" ->
            [i \in Server |-> [j \in Server |-> FALSE]]

\* Optional override point. Not needed for the current encoding, but kept here
\* to make the wrapper self-contained if top-level updates later need remapping.
RaftMapArgs(op, mapFunction, cur, args) ==
    args

\* -------------------------------------------------------------------------
\* Apply trace updates to variables

RaftUpdateVariables(t) ==
    /\ IF "messages" \in DOMAIN t
       THEN messages' = UpdateVariable(messages, "messages", t)
       ELSE TRUE
    /\ IF "acked" \in DOMAIN t
       THEN acked' = UpdateVariable(acked, "acked", t)
       ELSE TRUE
    /\ IF "electionCtr" \in DOMAIN t
       THEN electionCtr' = UpdateVariable(electionCtr, "electionCtr", t)
       ELSE TRUE
    /\ IF "restartCtr" \in DOMAIN t
       THEN restartCtr' = UpdateVariable(restartCtr, "restartCtr", t)
       ELSE TRUE
    /\ IF "currentTerm" \in DOMAIN t
       THEN currentTerm' = UpdateVariable(currentTerm, "currentTerm", t)
       ELSE TRUE
    /\ IF "state" \in DOMAIN t
       THEN state' = UpdateVariable(state, "state", t)
       ELSE TRUE
    /\ IF "votedFor" \in DOMAIN t
       THEN votedFor' = UpdateVariable(votedFor, "votedFor", t)
       ELSE TRUE
    /\ IF "log" \in DOMAIN t
       THEN log' = UpdateVariable(log, "log", t)
       ELSE TRUE
    /\ IF "commitIndex" \in DOMAIN t
       THEN commitIndex' = UpdateVariable(commitIndex, "commitIndex", t)
       ELSE TRUE
    /\ IF "votesGranted" \in DOMAIN t
       THEN votesGranted' = UpdateVariable(votesGranted, "votesGranted", t)
       ELSE TRUE
    /\ IF "nextIndex" \in DOMAIN t
       THEN nextIndex' = UpdateVariable(nextIndex, "nextIndex", t)
       ELSE TRUE
    /\ IF "matchIndex" \in DOMAIN t
       THEN matchIndex' = UpdateVariable(matchIndex, "matchIndex", t)
       ELSE TRUE
    /\ IF "pendingResponse" \in DOMAIN t
       THEN pendingResponse' = UpdateVariable(pendingResponse, "pendingResponse", t)
       ELSE TRUE

\* -------------------------------------------------------------------------
\* Event predicates

HasEventArgs(n) ==
    /\ "event_args" \in DOMAIN logline
    /\ Len(logline.event_args) >= n

IsRestart ==
    /\ IsEvent("Restart")
    /\ IF HasEventArgs(1)
       THEN Restart(logline.event_args[1])
       ELSE \E i \in Server : Restart(i)

IsRequestVote ==
    /\ IsEvent("RequestVote")
    /\ IF HasEventArgs(1)
       THEN RequestVote(logline.event_args[1])
       ELSE \E i \in Server : RequestVote(i)

IsBecomeLeader ==
    /\ IsEvent("BecomeLeader")
    /\ IF HasEventArgs(1)
       THEN BecomeLeader(logline.event_args[1])
       ELSE \E i \in Server : BecomeLeader(i)

IsAdvanceCommitIndex ==
    /\ IsEvent("AdvanceCommitIndex")
    /\ IF HasEventArgs(1)
       THEN AdvanceCommitIndex(logline.event_args[1])
       ELSE \E i \in Server : AdvanceCommitIndex(i)

IsAppendEntries ==
    /\ IsEvent("AppendEntries")
    /\ IF HasEventArgs(2)
       THEN AppendEntries(logline.event_args[1], logline.event_args[2])
       ELSE \E i, j \in Server : AppendEntries(i, j)

IsUpdateTerm ==
    /\ IsEvent("UpdateTerm")
    /\ UpdateTerm

IsHandleRequestVoteRequest ==
    /\ IsEvent("HandleRequestVoteRequest")
    /\ HandleRequestVoteRequest

IsHandleRequestVoteResponse ==
    /\ IsEvent("HandleRequestVoteResponse")
    /\ HandleRequestVoteResponse

IsRejectAppendEntriesRequest ==
    /\ IsEvent("RejectAppendEntriesRequest")
    /\ RejectAppendEntriesRequest

IsAcceptAppendEntriesRequest ==
    /\ IsEvent("AcceptAppendEntriesRequest")
    /\ AcceptAppendEntriesRequest

IsHandleAppendEntriesResponse ==
    /\ IsEvent("HandleAppendEntriesResponse")
    /\ HandleAppendEntriesResponse

RaftTraceNext ==
        \/ IsRestart
        \/ IsRequestVote
        \/ IsBecomeLeader
        \/ IsAdvanceCommitIndex
        \/ IsAppendEntries
        \/ IsUpdateTerm
        \/ IsHandleRequestVoteRequest
        \/ IsHandleRequestVoteResponse
        \/ IsRejectAppendEntriesRequest
        \/ IsAcceptAppendEntriesRequest
        \/ IsHandleAppendEntriesResponse

ComposedNext ==
    FALSE

BaseSpec == Init /\ [][Next \/ ComposedNext]_vars

=============================================================================
