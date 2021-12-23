add_library(config proto/config.pb.cc)
target_include_directories(config PUBLIC ${PROJECT_SOURCE_DIR})
