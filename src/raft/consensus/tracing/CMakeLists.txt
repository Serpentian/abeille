add_library(raft_tracing src/raft_tracing.cpp)
target_include_directories(raft_tracing PUBLIC ${ABEILLE_INCLUDE_ROOT})
target_link_libraries(raft_tracing PUBLIC tlatrace)
