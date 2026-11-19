#include "FilesystemDeduplicator.hpp"

namespace monix::collectors::fs {

FilesystemDeduplicator::FilesystemDeduplicator(std::uint32_t window_ms)
  : window_ms_(window_ms) {}

bool FilesystemDeduplicator::isDuplicate(const FilesystemEvent& event, std::int64_t now_ms) {
  std::lock_guard<std::mutex> lock(mu_);

  if (window_ms_ == 0) {
    entries_.clear();
    expiry_.clear();
    return false;
  }

  while (!expiry_.empty()) {
    auto expired = expiry_.begin();
    if (now_ms < expired->first ||
        static_cast<std::uint64_t>(now_ms) -
                static_cast<std::uint64_t>(expired->first) < window_ms_) {
      break;
    }
    auto entry = entries_.find(expired->second);
    if (entry != entries_.end() && entry->second.expiry == expired) {
      entries_.erase(entry);
    }
    expiry_.erase(expired);
  }

  std::string key = event.path.string() + ":" +
                    std::to_string(static_cast<int>(event.kind));

  auto it = entries_.find(key);
  if (it != entries_.end()) return true;

  Entry entry;
  entry.kind = event.kind;
  entry.path = event.path.string();
  entry.timestamp_ms = now_ms;
  entry.expiry = expiry_.emplace(now_ms, key);
  entries_[std::move(key)] = std::move(entry);
  return false;
}

std::size_t FilesystemDeduplicator::size() const {
  std::lock_guard<std::mutex> lock(mu_);
  return entries_.size();
}

void FilesystemDeduplicator::clear() {
  std::lock_guard<std::mutex> lock(mu_);
  entries_.clear();
  expiry_.clear();
}

void FilesystemDeduplicator::setWindow(std::uint32_t window_ms) {
  std::lock_guard<std::mutex> lock(mu_);
  window_ms_ = window_ms;
  if (window_ms_ == 0) {
    entries_.clear();
    expiry_.clear();
  }
}

}  // namespace monix::collectors::fs
