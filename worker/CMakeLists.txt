add_library(abstract_task INTERFACE)
target_include_directories(abstract_task INTERFACE ${PROJECT_SOURCE_DIR})

add_executable(worker_client cmd/main.cpp src/worker_client.cpp src/dlfcn_wrapper.cpp src/task_registry.cpp)
target_include_directories(worker_client PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(worker_client PUBLIC rpc utils common abstract_task)
