find_package(Protobuf REQUIRED)

add_library(task SHARED proto/task.pb.cc src/abstract_task.cpp src/task.cpp)
target_include_directories(task PUBLIC ${PROJECT_SOURCE_DIR} ${Protobuf_INCLUDE_DIRS})
target_link_libraries(task PUBLIC utils errors ${Protobuf_LIBRARIES})

add_executable(user_client
                cmd/main.cpp
                src/api.cpp
                src/registry.cpp
                src/commands.cpp
                src/user_client.cpp
)
target_include_directories(user_client PUBLIC ${ABEILLE_INCLUDE_ROOT})
target_link_libraries(user_client PUBLIC task rpc utils linenoise config)
