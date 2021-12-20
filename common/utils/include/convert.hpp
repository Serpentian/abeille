#ifndef ABEILLE_UTILS_CONVERT_H_
#define ABEILLE_UTILS_CONVERT_H_

#include <cstdint>
#include <string>

#include "common/rpc/proto/abeille.grpc.pb.h"

uint64_t address2uint(const std::string &address);

std::string uint2address(uint64_t n);

// ExtractAddress extracts address from the strings of the form
// "protocol:ip:port".
std::string ExtractAddress(const std::string &str);

// Split splits the string by the given character.
// It ignores repeated delimiter characters.
std::vector<std::string> Split(const std::string &str, char c);

#endif  // ABEILLE_UTILS_CONVERT_H_
