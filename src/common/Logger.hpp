#pragma once

#include <chrono>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>

namespace common {

class Logger {
public:
  static void info(const std::string &message) { log("INFO", message); }
  static void warn(const std::string &message) { log("WARN", message); }
  static void error(const std::string &message) { log("ERROR", message); }

private:
  static void log(const char *level, const std::string &message) {
    static std::mutex mutex;
    std::lock_guard<std::mutex> lock(mutex);
    const auto now = std::chrono::system_clock::now();
    const auto time = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
    localtime_r(&time, &tm);
    std::cerr << std::put_time(&tm, "%F %T") << " [" << level << "] " << message << '\n';
  }
};

} // namespace common
