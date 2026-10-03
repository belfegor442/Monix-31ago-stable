#include "LogExport.hpp"

#include "../../MonixApp.hpp"
#include "../../core/TextUtils.hpp"

#include <windows.h>
#include <filesystem>
#include <fstream>
#include <algorithm>

using namespace monix;

namespace {

std::string ToUtf8(const std::wstring& value) {
  if (value.empty()) {
    return {};
  }
  const int size = WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
  if (size <= 0) {
    return {};
  }
  std::string converted(static_cast<std::size_t>(size), '\0');
  WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), converted.data(), size, nullptr, nullptr);
  return converted;
}

}

void MonixApp::ExportLogsJson() const {
  std::filesystem::create_directories(paths_.exportsDir);
  const auto path = paths_.exportsDir / (state_.session.id + L"-logs.json");
  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  std::ofstream output(path, std::ios::binary);
  if (!output) {
    return;
  }
  output << "\xEF\xBB\xBF[\n";
  for (std::size_t i = 0; i < state_.logState.entries.size(); ++i) {
    const auto& entry = state_.logState.entries[i];
    output << "  {\"timestamp\":\"" << ToUtf8(EscapeJson(entry.fullTimestamp))
           << "\",\"level\":\"" << ToUtf8(EscapeJson(entry.severity))
           << "\",\"domain\":\"" << ToUtf8(EscapeJson(entry.domain))
           << "\",\"module\":\"" << ToUtf8(EscapeJson(entry.module))
           << "\",\"service\":\"" << ToUtf8(EscapeJson(entry.service))
           << "\",\"message\":\"" << ToUtf8(EscapeJson(entry.message))
           << "\",\"metadata\":\"" << ToUtf8(EscapeJson(entry.metadata))
           << "\",\"session_id\":\"" << ToUtf8(EscapeJson(entry.sessionId))
           << "\",\"user_id\":\"" << ToUtf8(EscapeJson(entry.userId))
           << "\",\"event_id\":" << entry.eventId
           << ",\"process_id\":" << entry.processId
           << ",\"thread_id\":" << entry.threadId
           << ",\"repeat_count\":" << entry.repeatCount
           << "}" << (i + 1 == state_.logState.entries.size() ? "\n" : ",\n");
    if (!output.good()) {
      return;
    }
  }
  output << "]\n";
}

void MonixApp::ExportLogsCsv() const {
  std::filesystem::create_directories(paths_.exportsDir);
  const auto path = paths_.exportsDir / (state_.session.id + L"-logs.csv");
  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  std::ofstream output(path, std::ios::binary);
  if (!output) {
    return;
  }
  output << "\xEF\xBB\xBFtimestamp,level,domain,module,service,event_id,process_id,thread_id,repeat_count,message,metadata\n";
  for (const auto& entry : state_.logState.entries) {
    auto csvEscape = [](std::wstring s) -> std::wstring {
      std::wstring result = L"\"";
      for (wchar_t c : s) {
        if (c == L'"') result += L"\"\"";
        else if (c == L'\n') result += L' ';
        else if (c == L'\r') result += L' ';
        else result += c;
      }
      result += L"\"";
      return result;
    };
    output << ToUtf8(csvEscape(entry.fullTimestamp)) << ","
           << ToUtf8(csvEscape(entry.severity)) << ","
           << ToUtf8(csvEscape(entry.domain)) << ","
           << ToUtf8(csvEscape(entry.module)) << ","
           << ToUtf8(csvEscape(entry.service)) << ","
           << entry.eventId << ","
           << entry.processId << ","
           << entry.threadId << ","
           << entry.repeatCount << ","
           << ToUtf8(csvEscape(entry.message)) << ","
           << ToUtf8(csvEscape(entry.metadata)) << "\n";
    if (!output.good()) {
      return;
    }
  }
}
