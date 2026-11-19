#pragma once

#include "FilesystemTypes.hpp"

#include <map>
#include <unordered_map>
#include <mutex>
#include <string>

namespace monix::collectors::fs {

class FilesystemDeduplicator {
public:
  explicit FilesystemDeduplicator(std::uint32_t window_ms = 200);

  bool isDuplicate(const FilesystemEvent& event, std::int64_t now_ms);
  std::size_t size() const;
  void clear();
  void setWindow(std::uint32_t window_ms);

private:
  using ExpiryIndex = std::multimap<std::int64_t, std::string>;

  struct Entry {
    FilesystemEventKind kind;
    std::string path;
    std::int64_t timestamp_ms = 0;
    ExpiryIndex::iterator expiry;
  };

  std::uint32_t window_ms_;
  mutable std::mutex mu_;
  std::unordered_map<std::string, Entry> entries_;
  ExpiryIndex expiry_;
};

}  // namespace monix::collectors::fs
