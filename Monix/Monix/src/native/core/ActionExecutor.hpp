#pragma once

#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "../events/EventBus.hpp"
#include "../events/SystemEvent.hpp"
#include "snapshot/SystemSnapshot.hpp"

namespace monix {

enum class ActionType : uint8_t {
  KillProcess,
  SuspendProcess,
  ResumeProcess,
  BlockNetwork,
  UnblockNetwork,
  RunDiagnostic,
  RunScram,
  ExportSnapshot,
  ExportTimeline,
  ClearTimeline,
  CreateSnapshot,
  RunBaselineCheck,
  Custom
};

enum class ActionStatus : uint8_t {
  Pending,
  Running,
  Completed,
  Failed,
  Cancelled,
  Denied
};

struct ActionRequest {
  uint64_t id = 0;
  uint64_t timestampNs = 0;
  ActionType type = ActionType::Custom;
  std::wstring description;
  int targetPid = 0;
  std::wstring targetName;
  std::wstring payload;
  EventSeverity severity = EventSeverity::Info;
};

struct ActionResult {
  uint64_t requestId = 0;
  uint64_t timestampNs = 0;
  ActionStatus status = ActionStatus::Pending;
  ActionType requestType = ActionType::Custom;
  std::wstring message;
  std::wstring detail;
  int exitCode = 0;
  double durationMs = 0.0;
};

struct ActionDefinition {
  ActionType type = ActionType::Custom;
  std::wstring name;
  std::wstring description;
  std::wstring category;
  bool requiresConfirmation = false;
  bool requiresAdmin = false;
  int maxPerMinute = 10;
  EventSeverity defaultSeverity = EventSeverity::Medium;
};

class ActionExecutor {
public:
  using ActionHandler = std::function<ActionResult(const ActionRequest&)>;

  ActionExecutor() {
    RegisterBuiltinActions();
  }

  void RegisterAction(ActionType type, ActionHandler handler) {
    std::lock_guard<std::mutex> lock(mutex_);
    handlers_[type] = std::move(handler);
  }

  ActionResult Execute(const ActionRequest& request) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (rateLimiter_[request.type] >= GetDef(request.type).maxPerMinute) {
      ActionResult result;
      result.requestId = request.id;
      result.status = ActionStatus::Denied;
      result.message = L"Rate limit exceeded";
      return result;
    }

    auto it = handlers_.find(request.type);
    if (it == handlers_.end()) {
      ActionResult result;
      result.requestId = request.id;
      result.status = ActionStatus::Failed;
      result.message = L"No handler registered for action type";
      return result;
    }

    rateLimiter_[request.type]++;
    ActionResult result = it->second(request);
    result.requestType = request.type;
    history_.push_back(result);
    if (history_.size() > 1000) history_.erase(history_.begin());

    return result;
  }

  std::vector<ActionDefinition> AvailableActions() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<ActionDefinition> defs;
    for (const auto& [type, def] : definitions_) {
      defs.push_back(def);
    }
    return defs;
  }

  std::vector<ActionResult> History() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return history_;
  }

  std::vector<ActionResult> HistoryByType(ActionType type) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<ActionResult> filtered;
    for (const auto& r : history_) {
      if (r.requestType == type) filtered.push_back(r);
    }
    return filtered;
  }

  void ResetRateLimiters() {
    std::lock_guard<std::mutex> lock(mutex_);
    rateLimiter_.clear();
  }

  int ExecutedCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<int>(history_.size());
  }

  int SuccessCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    int count = 0;
    for (const auto& r : history_) {
      if (r.status == ActionStatus::Completed) count++;
    }
    return count;
  }

  int FailedCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    int count = 0;
    for (const auto& r : history_) {
      if (r.status == ActionStatus::Failed) count++;
    }
    return count;
  }

private:
  ActionDefinition GetDef(ActionType type) const {
    auto it = definitions_.find(type);
    if (it != definitions_.end()) return it->second;
    return {};
  }

  void RegisterBuiltinActions() {
    definitions_[ActionType::KillProcess] = {
      ActionType::KillProcess, L"Kill Process", L"Terminate a process by PID",
      L"process", true, false, 5, EventSeverity::High
    };
    definitions_[ActionType::SuspendProcess] = {
      ActionType::SuspendProcess, L"Suspend Process", L"Suspend a process by PID",
      L"process", false, false, 10, EventSeverity::Medium
    };
    definitions_[ActionType::ResumeProcess] = {
      ActionType::ResumeProcess, L"Resume Process", L"Resume a suspended process",
      L"process", false, false, 10, EventSeverity::Medium
    };
    definitions_[ActionType::BlockNetwork] = {
      ActionType::BlockNetwork, L"Block Network", L"Block network for a process",
      L"network", true, true, 3, EventSeverity::High
    };
    definitions_[ActionType::UnblockNetwork] = {
      ActionType::UnblockNetwork, L"Unblock Network", L"Restore network for a process",
      L"network", false, true, 10, EventSeverity::Medium
    };
    definitions_[ActionType::RunDiagnostic] = {
      ActionType::RunDiagnostic, L"Run Diagnostic", L"Execute diagnostic check",
      L"diagnostic", false, false, 20, EventSeverity::Info
    };
    definitions_[ActionType::RunScram] = {
      ActionType::RunScram, L"Run SCRAM", L"Execute SCRAM risk evaluation",
      L"scram", false, false, 20, EventSeverity::Info
    };
    definitions_[ActionType::ExportSnapshot] = {
      ActionType::ExportSnapshot, L"Export Snapshot", L"Export current snapshot to file",
      L"export", false, false, 10, EventSeverity::Info
    };
    definitions_[ActionType::ExportTimeline] = {
      ActionType::ExportTimeline, L"Export Timeline", L"Export timeline to file",
      L"export", false, false, 5, EventSeverity::Info
    };
    definitions_[ActionType::ClearTimeline] = {
      ActionType::ClearTimeline, L"Clear Timeline", L"Clear all timeline entries",
      L"timeline", true, false, 1, EventSeverity::High
    };
    definitions_[ActionType::CreateSnapshot] = {
      ActionType::CreateSnapshot, L"Create Snapshot", L"Force a snapshot collection",
      L"snapshot", false, false, 30, EventSeverity::Info
    };
    definitions_[ActionType::RunBaselineCheck] = {
      ActionType::RunBaselineCheck, L"Baseline Check", L"Check current values against baselines",
      L"diagnostic", false, false, 10, EventSeverity::Info
    };
  }

  std::unordered_map<ActionType, ActionHandler> handlers_;
  std::unordered_map<ActionType, ActionDefinition> definitions_;
  std::unordered_map<ActionType, int> rateLimiter_;
  std::vector<ActionResult> history_;
  mutable std::mutex mutex_;
};

}
