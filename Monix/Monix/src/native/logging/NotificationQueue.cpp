#include "NotificationQueue.hpp"

#include <algorithm>

namespace monix {

NotificationQueue::NotificationQueue(const NotificationQueueConfig& config)
    : config_(config) {
  // A non-positive stack size disables queued notifications. Clamp duration
  // so invalid config values cannot create immediately-expired toast entries.
  config_.maxStack = std::max(0, config_.maxStack);
  config_.durationMs = std::max(250, config_.durationMs);
}

void NotificationQueue::Queue(const LogEntry& entry) {
  bool shouldPlaySound = false;
  int soundLevel = 0;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!config_.enabled || config_.maxStack <= 0) return;
    if (entry.level != LogLevel::Error && entry.level != LogLevel::Critical) return;

    NotificationItem item;
    item.title = entry.domain + L" :: " + entry.severity;
    item.message = entry.message;
    item.color = entry.color;
    item.level = entry.level;
    item.eventId = entry.eventId;
    item.expiresAtMs = GetTickCount64() + config_.durationMs;
    // Append in O(1), then discard the oldest entries if the stack is full.
    // resize(maxStack) would keep the oldest items and silently discard this new alert.
    items_.push_back(std::move(item));
    if (static_cast<int>(items_.size()) > config_.maxStack) {
      const auto excess = items_.size() - static_cast<std::size_t>(config_.maxStack);
      items_.erase(items_.begin(), items_.begin() + static_cast<std::ptrdiff_t>(excess));
    }
    if (onAlertSound) {
      shouldPlaySound = true;
      soundLevel = static_cast<int>(entry.level);
    }
  }
  if (shouldPlaySound && onAlertSound) {
    onAlertSound(soundLevel);
  }
}

void NotificationQueue::Reconfigure(const NotificationQueueConfig& config) {
  std::lock_guard<std::mutex> lock(mutex_);
  config_ = config;
  config_.maxStack = std::max(0, config_.maxStack);
  config_.durationMs = std::max(250, config_.durationMs);
  if (!config_.enabled || config_.maxStack <= 0) {
    items_.clear();
  } else if (config_.maxStack <= 0) {
    items_.clear();
  } else if (static_cast<int>(items_.size()) > config_.maxStack) {
    items_.erase(items_.begin(),
                 items_.end() - config_.maxStack);
  }
}

void NotificationQueue::Tick() {
  std::lock_guard<std::mutex> lock(mutex_);
  const ULONGLONG now = GetTickCount64();
  items_.erase(
    std::remove_if(items_.begin(), items_.end(),
                   [now](const NotificationItem& item) {
                     return now >= item.expiresAtMs;
                   }),
    items_.end());
}

void NotificationQueue::Clear() {
  std::lock_guard<std::mutex> lock(mutex_);
  items_.clear();
}

void NotificationQueue::SetToast(const std::wstring& message) {
  std::lock_guard<std::mutex> lock(mutex_);
  toastMessage_ = message;
  toastUntilMs_ = GetTickCount64() + 2400;
}

void NotificationQueue::TickToast() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!toastMessage_.empty() && GetTickCount64() >= toastUntilMs_) {
    toastMessage_.clear();
    toastUntilMs_ = 0;
  }
}

bool NotificationQueue::HasToast() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return !toastMessage_.empty() && GetTickCount64() < toastUntilMs_;
}

} // namespace monix
