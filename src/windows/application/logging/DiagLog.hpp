#pragma once

#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/spdlog.h>

#include <filesystem>
#include <memory>
#include <utility>

namespace monix {

// Development diagnostic logger backed by spdlog. Writes logs/diag.log
// (append) so shader/renderer bootstrap traces survive across runs without
// the manual fopen/fprintf dance. Safe to call from any thread; lazily
// initialized on first use.
class DiagLog {
public:
  template <typename... Args>
  static void Info(fmt::format_string<Args...> fmt, Args&&... args) {
    Logger()->info(fmt, std::forward<Args>(args)...);
  }

  template <typename... Args>
  static void Warn(fmt::format_string<Args...> fmt, Args&&... args) {
    Logger()->warn(fmt, std::forward<Args>(args)...);
  }

  template <typename... Args>
  static void Error(fmt::format_string<Args...> fmt, Args&&... args) {
    Logger()->error(fmt, std::forward<Args>(args)...);
  }

  static void Flush() { Logger()->flush(); }

private:
  static std::shared_ptr<spdlog::logger> Create() {
    try {
      std::error_code ec;
      std::filesystem::create_directories("logs", ec);
      auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(
          "logs/diag.log", true);
      sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%l] %v");
      auto logger = std::make_shared<spdlog::logger>("monix-diag", sink);
      logger->set_level(spdlog::level::trace);
      logger->flush_on(spdlog::level::warn);
      return logger;
    } catch (...) {
      return spdlog::default_logger();
    }
  }

  static std::shared_ptr<spdlog::logger>& Logger() {
    static std::shared_ptr<spdlog::logger> instance = Create();
    return instance;
  }
};

}  // namespace monix
