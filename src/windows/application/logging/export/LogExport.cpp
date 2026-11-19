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

bool HasVisibleEventId(const LogEntry& entry) {
  return entry.severity == L"WARNING" || entry.severity == L"WARN" ||
         entry.severity == L"ERROR";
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
           << "\",\"event_id\":";
    if (HasVisibleEventId(entry)) output << entry.eventId;
    else output << "null";
    output << ",\"process_id\":" << entry.processId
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
    auto csvEscape = [](const std::wstring& s) -> std::wstring {
      std::wstring result = L"\"";
      result.reserve(s.size() + 2);
      for (wchar_t c : s) {
        if (c == L'"') result += L"\"\"";
        else if (c == L'\n') result += L' ';
        else if (c == L'\r') result += L' ';
        else result += c;
      }
      result += L"\"";
      return result;
    };
    const std::string visibleEventId = HasVisibleEventId(entry)
      ? std::to_string(entry.eventId) : std::string{};
    output << ToUtf8(csvEscape(entry.fullTimestamp)) << ","
           << ToUtf8(csvEscape(entry.severity)) << ","
           << ToUtf8(csvEscape(entry.domain)) << ","
           << ToUtf8(csvEscape(entry.module)) << ","
           << ToUtf8(csvEscape(entry.service)) << ","
           << "\"" << visibleEventId << "\","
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


namespace {
std::wstring EscapeXmlWide(const std::wstring& value) {
  std::wstring out;
  out.reserve(value.size() + 16);
  for (wchar_t ch : value) {
    switch (ch) {
      case L'&': out += L"&amp;"; break;
      case L'<': out += L"&lt;"; break;
      case L'>': out += L"&gt;"; break;
      case L'"': out += L"&quot;"; break;
      case L'\'': out += L"&apos;"; break;
      default: out.push_back(ch); break;
    }
  }
  return out;
}
}

void MonixApp::ExportLogsTxt() const {
  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  if (state_.logState.demoMode) return;
  std::filesystem::create_directories(paths_.exportsDir);
  const auto path = paths_.exportsDir / (state_.session.id + L"-logs.txt");
  std::ofstream output(path, std::ios::binary);
  if (!output) return;
  output << "\xEF\xBB\xBF";
  for (const auto& entry : state_.logState.entries) {
    std::wstring line = entry.fullTimestamp + L" [" + entry.severity + L"] [" + entry.domain + L"]";
    if (!entry.module.empty()) line += L" [module=" + entry.module + L"]";
    if (!entry.service.empty()) line += L" [service=" + entry.service + L"]";
    if (HasVisibleEventId(entry)) {
      line += L" [event=" + std::to_wstring(entry.eventId) + L"]";
    }
    line += L" [pid=" + std::to_wstring(entry.processId) + L"] [tid=" +
      std::to_wstring(entry.threadId) + L"] " + entry.message;
    output << ToUtf8(line) << "\r\n";
    if (!entry.metadata.empty()) output << ToUtf8(L"    metadata: " + entry.metadata) << "\r\n";
    if (!output.good()) return;
  }
}

void MonixApp::ExportLogsXml() const {
  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  if (state_.logState.demoMode) return;
  std::filesystem::create_directories(paths_.exportsDir);
  const auto path = paths_.exportsDir / (state_.session.id + L"-logs.xml");
  std::ofstream output(path, std::ios::binary);
  if (!output) return;
  output << "\xEF\xBB\xBF<?xml version=\"1.0\" encoding=\"UTF-8\"?>\r\n<monix-log session=\""
         << ToUtf8(EscapeXmlWide(state_.session.id)) << "\">\r\n";
  for (const auto& entry : state_.logState.entries) {
    output << "  <event";
    if (HasVisibleEventId(entry)) output << " id=\"" << entry.eventId << "\"";
    output << " sequence=\"" << entry.sequenceId
           << "\" level=\"" << ToUtf8(EscapeXmlWide(entry.severity))
           << "\" category=\"" << ToUtf8(EscapeXmlWide(entry.domain)) << "\">\r\n"
           << "    <timestamp>" << ToUtf8(EscapeXmlWide(entry.fullTimestamp)) << "</timestamp>\r\n"
           << "    <source module=\"" << ToUtf8(EscapeXmlWide(entry.module))
           << "\" service=\"" << ToUtf8(EscapeXmlWide(entry.service)) << "\" />\r\n"
           << "    <process pid=\"" << entry.processId << "\" tid=\"" << entry.threadId << "\" />\r\n"
           << "    <message>" << ToUtf8(EscapeXmlWide(entry.message)) << "</message>\r\n"
           << "    <metadata>" << ToUtf8(EscapeXmlWide(entry.metadata)) << "</metadata>\r\n"
           << "  </event>\r\n";
    if (!output.good()) return;
  }
  output << "</monix-log>\r\n";
}
