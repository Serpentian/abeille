add_library(config proto/config.pb.cc)
target_include_directories(config PUBLIC ${ABEILLE_INCLUDE_ROOT})
