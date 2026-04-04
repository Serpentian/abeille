# abeille

## Несовместимости реализации со спецификацией Raft

В этом разделе фиксируются подтверждённые расхождения между реализацией `abeille` и формальной спецификацией `spec/Raft.tla`, обнаруженные при проверке трасс исполнения через `spec/RaftTrace.tla`.

Запись в этот раздел добавляется только тогда, когда:
- расхождение воспроизводится на трассе исполнения;
- TLC не может сопоставить трассу со спецификацией;
- причина расхождения локализована в реализации, а не в инструментарии трассировки или в trace wrapper.

### 1. Начальное значение `currentTerm` в реализации не совпадает со спецификацией

В спецификации начальное состояние задаётся так:

```tla
InitServerVars == /\ currentTerm = [i \in Server |-> 1]
                  /\ state       = [i \in Server |-> Follower]
                  /\ votedFor    = [i \in Server |-> Nil]
```

То есть каждый сервер стартует с `currentTerm = 1`.

В реализации поле `current_term_` инициализируется значением `0`:

```cpp
Term current_term_ = 0;
```

Из-за этого первое событие `RequestVote` в трассе переводит узел из терма `0` в терм `1`, тогда как в спецификации первый запуск выборов должен переводить его из `1` в `2`.

#### Следствие

Самое первое событие выборов уже не соответствует действию `RequestVote(i)` из спецификации. TLC ожидает, что после первого перехода выборов значение `currentTerm` станет `2`, а в трассе видит `1`.


```
<<"Failed matching the trace to (a prefix of) a behavior:", [messages |-> <<[op |-> "AddElementToBag", args |-> <<[mtype |-> "RequestVoteRequest", mterm |-> 1, mdest |-> "127.0.0.1:50050", mlastLogTerm |-> 0, mlastLogIndex |-> 0, msource |-> "127.0.0.1:50051"]>>, path |-> <<>>], [op |-> "AddElementToBag", args |-> <<[mtype |-> "RequestVoteRequest", mterm |-> 1, mdest |-> "127.0.0.1:50051", mlastLogTerm |-> 0, mlastLogIndex |-> 0, msource |-> "127.0.0.1:50051"]>>, path |-> <<>>], [op |-> "AddElementToBag", args |-> <<[mtype |-> "RequestVoteRequest", mterm |-> 1, mdest |-> "127.0.0.1:50052", mlastLogTerm |-> 0, mlastLogIndex |-> 0, msource |-> "127.0.0.1:50051"]>>, path |-> <<>>]>>, electionCtr |-> <<[op |-> "Add", args |-> <<1>>, path |-> <<>>]>>, currentTerm |-> <<[op |-> "Update", args |-> <<1>>, path |-> <<"127.0.0.1:50051">>]>>, state |-> <<[op |-> "Update", args |-> <<"Candidate">>, path |-> <<"127.0.0.1:50051">>]>>, votedFor |-> <<[op |-> "Update", args |-> <<"127.0.0.1:50051">>, path |-> <<"127.0.0.1:50051">>]>>, votesGranted |-> <<[op |-> "Clear", args |-> <<>>, path |-> <<"127.0.0.1:50051">>], [op |-> "AddElement", args |-> <<"127.0.0.1:50051">>, path |-> <<"127.0.0.1:50051">>]>>, event_args |-> <<"127.0.0.1:50051">>, event |-> "RequestVote", logger |-> "05053a2e-28f3-69d1-0004-00003d8e2565"], "TLA+ debugger breakpoint hit count 2">>  FALSE
```

---

### 2. Узел отправляет `RequestVote` самому себе

В спецификации действие `RequestVote(i)` рассылает запросы только серверам из множества `Server \\ {i}`:

```tla
SendMultipleOnce(
    {[mtype         |-> RequestVoteRequest,
      mterm         |-> currentTerm[i] + 1,
      mlastLogTerm  |-> LastTerm(log[i]),
      mlastLogIndex |-> Len(log[i]),
      msource       |-> i,
      mdest         |-> j] : j \in Server \ {i}})
```

То есть кандидат не отправляет `RequestVoteRequest` самому себе.

В трассе реализации было зафиксировано сообщение, у которого адрес источника совпадает с адресом назначения. Это означает, что узел оказался в собственном списке `peers` и начал посылать `RequestVote` самому себе.

На практике это связано с тем, что собственный адрес удаляется из списка peer-ов некорректно, и в результате self-peer остаётся в пуле соединений.

#### Следствие

По спецификации кандидат рассылает `RequestVoteRequest` только узлам из `Server
\ {i}`. Собственный голос уже учитывается локально, поэтому self-RPC быть не
должно.

В реализации self-peer оставался в `peers`, из-за чего узел посылал
`RequestVote` самому себе. Это не только расходится со спецификацией, но и
может дважды учесть один и тот же голос:

- первый раз — через `voted_for_ = id_`;
- второй раз — через успешный ответ self-peer и `peer.have_vote_ = true`.

Из-за этого кандидат мог набрать «кворум» раньше, чем получил реальные голоса
от других узлов.

```
<<"Failed matching the trace to (a prefix of) a behavior:", [messages |-> <<[op |-> "AddElementToBag", args |-> <<[mtype |-> "RequestVoteRequest", mterm |-> 1, mdest |-> "127.0.0.1:50050", mlastLogTerm |-> 0, mlastLogIndex |-> 0, msource |-> "127.0.0.1:50051"]>>, path |-> <<>>], [op |-> "AddElementToBag", args |-> <<[mtype |-> "RequestVoteRequest", mterm |-> 1, mdest |-> "127.0.0.1:50051", mlastLogTerm |-> 0, mlastLogIndex |-> 0, msource |-> "127.0.0.1:50051"]>>, path |-> <<>>], [op |-> "AddElementToBag", args |-> <<[mtype |-> "RequestVoteRequest", mterm |-> 1, mdest |-> "127.0.0.1:50052", mlastLogTerm |-> 0, mlastLogIndex |-> 0, msource |-> "127.0.0.1:50051"]>>, path |-> <<>>]>>, electionCtr |-> <<[op |-> "Add", args |-> <<1>>, path |-> <<>>]>>, currentTerm |-> <<[op |-> "Update", args |-> <<1>>, path |-> <<"127.0.0.1:50051">>]>>, state |-> <<[op |-> "Update", args |-> <<"Candidate">>, path |-> <<"127.0.0.1:50051">>]>>, votedFor |-> <<[op |-> "Update", args |-> <<"127.0.0.1:50051">>, path |-> <<"127.0.0.1:50051">>]>>, votesGranted |-> <<[op |-> "Clear", args |-> <<>>, path |-> <<"127.0.0.1:50051">>], [op |-> "AddElement", args |-> <<"127.0.0.1:50051">>, path |-> <<"127.0.0.1:50051">>]>>, event_args |-> <<"127.0.0.1:50051">>, event |-> "RequestVote", logger |-> "05053a2e-28f3-69d1-0004-00003d8e2565"], "TLA+ debugger breakpoint hit count 2">>  FALSE
```

