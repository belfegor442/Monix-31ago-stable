#include "ProcessCollector.hpp"

#include <chrono>
#include <algorithm>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <tlhelp32.h>

namespace monix::collectors::proc {

ProcessCollectorConfig ProcessCollectorConfig::defaults() {
  ProcessCollectorConfig cfg;
  cfg.poll_interval_ms = 1000;
  cfg.track_suspended = false;
  cfg.capture_command_line = true;
  cfg.capture_working_directory = true;
  cfg.max_tracked = 10000;
  return cfg;
}

ProcessCollector::ProcessCollector() = default;

ProcessCollector::~ProcessCollector() {
  stop();
}

bool ProcessCollector::start(ProcessCollectorConfig config) {
  std::lock_guard<std::mutex> lock(mu_);
  if (running_ || stopping_ || poll_thread_.joinable()) return false;

  config_ = std::move(config);
  stopping_ = false;
  events_emitted_ = 0;
  tracked_.clear();
  initial_snapshot_ids_.clear();
  suspended_pids_.clear();
  previous_snapshot_ = ProcessSnapshot{};

  ProcessSnapshot snap;
  if (snap.capture(ProcessSnapshotCaptureMode::IdentityOnly)) {
    previous_snapshot_ = snap;
    for (const auto& info : snap.processes()) {
      tracked_[info.instance_id] = info;
      initial_snapshot_ids_.insert(info.instance_id);
    }
  }

  running_ = true;
  try {
    poll_thread_ = std::thread(&ProcessCollector::pollLoop, this);
  } catch (...) {
    running_ = false;
    stopping_ = false;
    throw;
  }
  return true;
}

bool ProcessCollector::stop() {
  {
    std::lock_guard<std::mutex> lock(mu_);
    if (!running_) return false;
    stopping_ = true;
    running_ = false;
  }
  stop_cv_.notify_all();

  if (poll_thread_.joinable()) {
    poll_thread_.join();
  }

  {
    std::lock_guard<std::mutex> lock(mu_);
    tracked_.clear();
    initial_snapshot_ids_.clear();
    suspended_pids_.clear();
    previous_snapshot_ = ProcessSnapshot{};
    stopping_ = false;
  }
  return true;
}

bool ProcessCollector::isRunning() const {
  return running_;
}

void ProcessCollector::setCallback(ProcessEventCallback callback) {
  std::lock_guard<std::mutex> lock(mu_);
  callback_ = std::move(callback);
}

ProcessSnapshot ProcessCollector::snapshot() const {
  std::lock_guard<std::mutex> lock(mu_);
  return previous_snapshot_;
}

ProcessCollectorStats ProcessCollector::trackingStats() const {
  std::lock_guard<std::mutex> lock(mu_);
  return ProcessCollectorStats{
    tracked_.size(),
    initial_snapshot_ids_.size()
  };
}

std::size_t ProcessCollector::trackedCount() const {
  return trackingStats().trackedCount;
}

std::size_t ProcessCollector::eventsEmitted() const {
  return events_emitted_;
}

std::size_t ProcessCollector::initialSnapshotCount() const {
  return trackingStats().initialSnapshotCount;
}

bool ProcessCollector::wasInInitialSnapshot(ProcessInstanceId id) const {
  std::lock_guard<std::mutex> lock(mu_);
  return initial_snapshot_ids_.find(id) != initial_snapshot_ids_.end();
}

ProcessId ProcessCollector::currentPid() {
  return static_cast<ProcessId>(GetCurrentProcessId());
}

ProcessId ProcessCollector::currentParentPid() {
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snap == INVALID_HANDLE_VALUE) return 0;

  DWORD myPid = GetCurrentProcessId();
  DWORD parentPid = 0;

  PROCESSENTRY32W pe;
  pe.dwSize = sizeof(pe);

  if (Process32FirstW(snap, &pe)) {
    do {
      if (pe.th32ProcessID == myPid) {
        parentPid = pe.th32ParentProcessID;
        break;
      }
    } while (Process32NextW(snap, &pe));
  }

  CloseHandle(snap);
  return parentPid;
}

void ProcessCollector::pollLoop() {
  bool firstPoll = true;
  while (running_) {
    ProcessSnapshot current;
    if (current.capture(ProcessSnapshotCaptureMode::IdentityOnly)) {
      std::vector<PendingEvent> pendingEvents;
      ProcessEventCallback callback;
      {
        std::lock_guard<std::mutex> lock(mu_);
        if (!running_) {
          break;
        }

        const ObservationOrigin origin = firstPoll
          ? ObservationOrigin::InitialSnapshot
          : ObservationOrigin::Polling;
        reconcile(current, origin, pendingEvents);
        previous_snapshot_ = current;
        firstPoll = false;
        callback = callback_;
      }

      for (const auto& event : pendingEvents) {
        events_emitted_++;
        if (callback) {
          callback(event.kind, event.origin, event.info);
        }
      }
    }

    std::unique_lock<std::mutex> lock(mu_);
    stop_cv_.wait_for(lock, std::chrono::milliseconds(config_.poll_interval_ms),
                      [this] { return stopping_; });
  }
}

void ProcessCollector::reconcile(
    const ProcessSnapshot& current,
    ObservationOrigin origin,
    std::vector<PendingEvent>& pendingEvents) {
  const auto queueEvent = [&pendingEvents, origin](
      ProcessEventKind kind,
      const ProcessInfo& info) {
    pendingEvents.push_back(PendingEvent{kind, origin, info});
  };

  for (const auto& info : current.processes()) {
    auto it = tracked_.find(info.instance_id);
    if (it == tracked_.end()) {
      if (tracked_.size() < config_.max_tracked) {
        tracked_[info.instance_id] = info;
        if (origin == ObservationOrigin::InitialSnapshot) {
          initial_snapshot_ids_.insert(info.instance_id);
        } else {
          queueEvent(ProcessEventKind::Started, info);
        }
      }
    } else {
      if (!info.is_alive() && it->second.is_alive()) {
        if (origin != ObservationOrigin::InitialSnapshot) {
          queueEvent(ProcessEventKind::Terminated, info);
        }
        tracked_.erase(it);
        initial_snapshot_ids_.erase(info.instance_id);
      } else if (config_.track_suspended) {
        const bool wasSuspended = suspended_pids_.count(info.pid) > 0;
        bool isSuspended = false;

        HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, info.pid);
        if (hProc) {
          DWORD exitCode = 0;
          if (GetExitCodeProcess(hProc, &exitCode)) {
            isSuspended = (exitCode == 259);
          }
          CloseHandle(hProc);
        }

        if (isSuspended && !wasSuspended) {
          suspended_pids_.insert(info.pid);
          if (origin != ObservationOrigin::InitialSnapshot) {
            queueEvent(ProcessEventKind::Suspended, info);
          }
        } else if (!isSuspended && wasSuspended) {
          suspended_pids_.erase(info.pid);
          if (origin != ObservationOrigin::InitialSnapshot) {
            queueEvent(ProcessEventKind::Resumed, info);
          }
        }
      }
    }
  }

  const auto removed = current.removedPids(previous_snapshot_);
  for (ProcessId pid : removed) {
    auto it = tracked_.begin();
    while (it != tracked_.end()) {
      if (it->second.pid == pid) {
        ProcessInfo terminated = it->second;
        terminated.exit_time_ms = current.captureTimeMs();
        if (origin != ObservationOrigin::InitialSnapshot) {
          queueEvent(ProcessEventKind::Terminated, terminated);
        }
        suspended_pids_.erase(pid);
        initial_snapshot_ids_.erase(it->first);
        it = tracked_.erase(it);
      } else {
        ++it;
      }
    }
  }
}

}  // namespace monix::collectors::proc
