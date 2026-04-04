#include "common/utils/include/logger.hpp"

#include <ctime>
#include <iostream>
#include <mutex>
#include <sstream>

namespace abeille {
namespace logger {

namespace {

std::mutex g_instance_uri_mutex;
std::string g_instance_uri;

std::string current_instance_uri() {
  std::lock_guard<std::mutex> guard(g_instance_uri_mutex);
  return g_instance_uri;
}

}  // namespace

std::string timestamp() {
  std::time_t now = std::time(nullptr);

  struct tm *tm;
  tm = localtime(&now);
  std::string s, m, h, D, M, Y;
  s = std::to_string(tm->tm_sec);
  m = std::to_string(tm->tm_min);
  h = std::to_string(tm->tm_hour);
  D = std::to_string(tm->tm_mday);
  M = std::to_string(tm->tm_mon + 1);
  Y = std::to_string(tm->tm_year + 1900);

  if (tm->tm_sec < 10) s = "0" + s;
  if (tm->tm_min < 10) m = "0" + m;
  if (tm->tm_hour < 10) h = "0" + h;
  if (tm->tm_mday < 10) D = "0" + D;
  if (tm->tm_mon + 1 < 10) M = "0" + M;

  std::string result =
      '[' + Y + '-' + M + '-' + D + 'T' + h + ':' + m + ':' + s + ']';
  return result;
}

void SetInstanceUri(const std::string &uri) {
  std::lock_guard<std::mutex> guard(g_instance_uri_mutex);
  g_instance_uri = uri;
}

void LOG_(LOG_LEVEL log_level, const char *file, const char *func,
          unsigned int line, const char *format, ...) {
  if (log_level > LOG_LEVEL_) {
    return;
  }

  va_list args;
  va_start(args, format);
  char message[512];
  vsnprintf(message, 512, format, args);
  va_end(args);

  // construct output before printing for thread safety
  std::stringstream stream;
  const std::string instance_uri = current_instance_uri();

  stream << LOG_LEVEL_COLOR[log_level];
  stream << '[' << LOG_LEVEL_PREFIX[log_level] << ']';
  stream << LOG_LEVEL_COLOR[log_level] << timestamp() << '['
         << LOG_LEVEL_PREFIX[log_level] << ']';

  if (!instance_uri.empty()) {
    stream << '[' << instance_uri << ']';
  }

  if (log_level >= LOG_LEVEL_TRACE) {
    stream << '[' << file << ':' << func << ':' << line << ']';
  } else {
    stream << '[' << file << ':' << func << ']';
  }

  if (log_level != LOG_LEVEL_TRACE) {
    stream << ": " << message;
  }

  stream << RESET_FONT << std::endl;

  std::cout << stream.str();
}

}  // namespace logger
}  // namespace abeille
