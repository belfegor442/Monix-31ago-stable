#pragma once

#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

#include "../core/snapshot/SystemSnapshot.hpp"
#include "../core/history/ProcessHistory.hpp"
#include "../core/history/NetworkHistory.hpp"
#include "../core/history/HardwareHistory.hpp"
#include "../core/Timeline.hpp"
#include "../core/SessionManager.hpp"
#include "../TextUtils.hpp"

namespace monix {

enum class ExportFormat : uint8_t {
  Json,
  Csv,
  Text,
  Html
};

struct ExportOptions {
  ExportFormat format = ExportFormat::Json;
  bool includeCpu = true;
  bool includeMemory = true;
  bool includeGpu = true;
  bool includeStorage = true;
  bool includeNetwork = true;
  bool includeProcesses = true;
  bool includeThermal = true;
  bool includePower = true;
  bool includeSecurity = true;
  bool includeTimeline = false;
  bool includeEvents = false;
  int maxProcesses = 50;
  int maxTimelineEntries = 200;
  std::wstring timestamp;
};

struct ExportResult {
  bool success = false;
  std::wstring content;
  std::wstring format;
  int fieldCount = 0;
  int entryCount = 0;
  std::wstring error;
};

class Exporter {
public:
  ExportResult ExportSnapshot(const SystemSnapshot& snap, const ExportOptions& opts) {
    ExportResult result;
    result.format = FormatName(opts.format);
    switch (opts.format) {
      case ExportFormat::Json: result.content = ToJson(snap, opts); break;
      case ExportFormat::Csv: result.content = ToCsv(snap, opts); break;
      case ExportFormat::Text: result.content = ToText(snap, opts); break;
      case ExportFormat::Html: result.content = ToHtml(snap, opts); break;
    }
    result.success = true;
    result.fieldCount = CountFields(opts);
    return result;
  }

  ExportResult ExportProcessHistory(const std::deque<ProcessRecord>& records, const ExportOptions& opts) {
    ExportResult result;
    result.format = FormatName(opts.format);
    result.entryCount = static_cast<int>(records.size());
    switch (opts.format) {
      case ExportFormat::Json: result.content = ProcessesToJson(records); break;
      case ExportFormat::Csv: result.content = ProcessesToCsv(records); break;
      default: result.content = ProcessesToText(records); break;
    }
    result.success = true;
    return result;
  }

  ExportResult ExportNetworkHistory(const std::deque<NetworkSample>& samples, const ExportOptions& opts) {
    ExportResult result;
    result.format = FormatName(opts.format);
    result.entryCount = static_cast<int>(samples.size());
    switch (opts.format) {
      case ExportFormat::Json: result.content = NetworkToJson(samples); break;
      case ExportFormat::Csv: result.content = NetworkToCsv(samples); break;
      default: result.content = NetworkToText(samples); break;
    }
    result.success = true;
    return result;
  }

  ExportResult ExportTimeline(const std::vector<TimelineEntry>& entries, const ExportOptions& opts) {
    ExportResult result;
    result.format = FormatName(opts.format);
    result.entryCount = static_cast<int>(entries.size());
    switch (opts.format) {
      case ExportFormat::Json: result.content = TimelineToJson(entries); break;
      case ExportFormat::Csv: result.content = TimelineToCsv(entries); break;
      default: result.content = TimelineToText(entries); break;
    }
    result.success = true;
    return result;
  }

  static std::wstring FormatName(ExportFormat fmt) {
    switch (fmt) {
      case ExportFormat::Json: return L"json";
      case ExportFormat::Csv: return L"csv";
      case ExportFormat::Text: return L"text";
      case ExportFormat::Html: return L"html";
    }
    return L"unknown";
  }

private:
  int CountFields(const ExportOptions& opts) const {
    int count = 4;
    if (opts.includeCpu) count += 8;
    if (opts.includeMemory) count += 4;
    if (opts.includeGpu) count += 4;
    if (opts.includeStorage) count += 5;
    if (opts.includeNetwork) count += 5;
    if (opts.includeProcesses) count += 2;
    if (opts.includeThermal) count += 3;
    if (opts.includePower) count += 4;
    if (opts.includeSecurity) count += 3;
    return count;
  }

  static std::wstring EscapeHtml(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size() + 16);
    for (wchar_t c : s) {
      switch (c) {
        case L'&':  out += L"&amp;"; break;
        case L'<':  out += L"&lt;"; break;
        case L'>':  out += L"&gt;"; break;
        case L'"':  out += L"&quot;"; break;
        case L'\'': out += L"&#39;"; break;
        default:    out += c;
      }
    }
    return out;
  }

  static std::wstring EscapeCsvField(const std::wstring& s) {
    if (s.find_first_of(L",\"\n\r") == std::wstring::npos) return s;
    std::wstring out = L"\"";
    for (wchar_t c : s) {
      if (c == L'"') out += L"\"\"";
      else out += c;
    }
    out += L"\"";
    return out;
  }

  std::wstring ToJson(const SystemSnapshot& snap, const ExportOptions& opts) {
    std::wstringstream ss;
    ss << L"{\n";
    ss << L"  \"id\": " << snap.id << L",\n";
    ss << L"  \"timestampNs\": " << snap.timestampNs << L",\n";
    ss << L"  \"host\": \"" << EscapeJson(snap.host) << L"\",\n";
    ss << L"  \"uptimeSeconds\": " << snap.uptimeSeconds;
    if (opts.includeCpu) {
      ss << L",\n  \"cpu\": {\n";
      ss << L"    \"pct\": " << snap.cpu.pct << L",\n";
      ss << L"    \"cores\": " << snap.cpu.cores << L",\n";
      ss << L"    \"logicalCpus\": " << snap.cpu.logicalCpus << L",\n";
      ss << L"    \"kernelTimePct\": " << snap.cpu.kernelTimePct << L",\n";
      ss << L"    \"userTimePct\": " << snap.cpu.userTimePct << L"\n";
      ss << L"  }";
    }
    if (opts.includeMemory) {
      ss << L",\n  \"memory\": {\n";
      ss << L"    \"usedBytes\": " << snap.memory.usedBytes << L",\n";
      ss << L"    \"totalBytes\": " << snap.memory.totalBytes << L",\n";
      ss << L"    \"availBytes\": " << snap.memory.availBytes;
      double pct = (snap.memory.totalBytes > 0) ?
        (static_cast<double>(snap.memory.usedBytes) / snap.memory.totalBytes * 100.0) : 0.0;
      ss << L",\n    \"usedPct\": " << pct;
      ss << L"\n  }";
    }
    if (opts.includeGpu && snap.gpu.pctValid) {
      ss << L",\n  \"gpu\": {\n";
      ss << L"    \"pct\": " << snap.gpu.pct << L",\n";
      ss << L"    \"tempC\": " << snap.gpu.tempC << L",\n";
      ss << L"    \"powerWatts\": " << snap.gpu.powerWatts << L",\n";
      ss << L"    \"vramUsedBytes\": " << snap.gpu.vramUsedBytes << L",\n";
      ss << L"    \"vramTotalBytes\": " << snap.gpu.vramTotalBytes;
      ss << L"\n  }";
    }
    if (opts.includeStorage) {
      ss << L",\n  \"storage\": {\n";
      ss << L"    \"readBytesPerSec\": " << snap.storage.readBytesPerSec << L",\n";
      ss << L"    \"writeBytesPerSec\": " << snap.storage.writeBytesPerSec << L",\n";
      ss << L"    \"totalBytes\": " << snap.storage.totalBytes << L",\n";
      ss << L"    \"freeBytes\": " << snap.storage.freeBytes << L",\n";
      ss << L"    \"queueLength\": " << snap.storage.queueLength;
      ss << L"\n  }";
    }
    if (opts.includeNetwork) {
      ss << L",\n  \"network\": {\n";
      ss << L"    \"upBytesPerSec\": " << snap.network.upBytesPerSec << L",\n";
      ss << L"    \"downBytesPerSec\": " << snap.network.downBytesPerSec << L",\n";
      ss << L"    \"inboundConnections\": " << snap.network.inboundConnections << L",\n";
      ss << L"    \"outboundConnections\": " << snap.network.outboundConnections << L",\n";
      ss << L"    \"pingRttMs\": " << snap.network.pingRttMs;
      ss << L"\n  }";
    }
    if (opts.includeProcesses) {
      ss << L",\n  \"processes\": {\n";
      ss << L"    \"count\": " << snap.processes.count << L",\n";
      ss << L"    \"threadCount\": " << snap.processes.threadCount << L",\n";
      ss << L"    \"handleCount\": " << snap.processes.handleCount;
      ss << L"\n  }";
    }
    if (opts.includeThermal) {
      ss << L",\n  \"thermal\": {\n";
      ss << L"    \"cpuCoreTempC\": " << snap.thermal.cpuCoreTempC << L",\n";
      ss << L"    \"fanCount\": " << snap.thermal.fanCount << L",\n";
      ss << L"    \"cpuThrottling\": " << snap.thermal.cpuThrottling;
      ss << L"\n  }";
    }
    if (opts.includePower) {
      ss << L",\n  \"power\": {\n";
      ss << L"    \"acLineStatus\": " << snap.power.acLineStatus << L",\n";
      ss << L"    \"batteryFlag\": " << snap.power.batteryFlag << L",\n";
      ss << L"    \"batteryChargePercent\": " << snap.power.batteryChargePercent << L",\n";
      ss << L"    \"batteryCycleCount\": " << snap.power.batteryCycleCount;
      ss << L"\n  }";
    }
    if (opts.includeSecurity) {
      ss << L",\n  \"security\": {\n";
      ss << L"    \"unsignedDriverCount\": " << snap.security.unsignedDriverCount << L",\n";
      ss << L"    \"suspiciousScriptHosts\": " << snap.security.suspiciousScriptHosts << L",\n";
      ss << L"    \"lsassAccessCount\": " << snap.security.lsassAccessCount;
      ss << L"\n  }";
    }
    ss << L"\n}";
    return ss.str();
  }

  std::wstring ToCsv(const SystemSnapshot& snap, const ExportOptions& opts) {
    std::wstringstream ss;
    ss << L"id,timestampNs,host,uptimeSeconds";
    if (opts.includeCpu) ss << L",cpuPct,cpuCores,cpuLogicalCpus,cpuKernelTimePct,cpuUserTimePct";
    if (opts.includeMemory) ss << L",memUsedBytes,memTotalBytes,memAvailBytes,memUsedPct";
    if (opts.includeGpu) ss << L",gpuPct,gpuTempC,gpuPowerWatts,gpuVramUsedBytes,gpuVramTotalBytes";
    if (opts.includeStorage) ss << L",storReadBps,storWriteBps,storTotalBytes,storFreeBytes,storQueueLen";
    if (opts.includeNetwork) ss << L",netUpBps,netDownBps,netInConns,netOutConns,netPingMs";
    if (opts.includeProcesses) ss << L",procCount,procThreads,procHandles";
    if (opts.includeThermal) ss << L",thermCpuCoreC,thermFanCount,thermThrottling";
    if (opts.includePower) ss << L",pwrAcLine,pwrBatFlag,pwrBatChargePct,pwrBatCycles";
    if (opts.includeSecurity) ss << L",secUnsignedDrivers,secSuspiciousScripts,secLsassAccess";
    ss << L"\n";

    ss << snap.id << L"," << snap.timestampNs << L"," << EscapeCsvField(snap.host) << L"," << snap.uptimeSeconds;
    if (opts.includeCpu) {
      ss << L"," << snap.cpu.pct << L"," << snap.cpu.cores << L"," << snap.cpu.logicalCpus
         << L"," << snap.cpu.kernelTimePct << L"," << snap.cpu.userTimePct;
    }
    if (opts.includeMemory) {
      double pct = (snap.memory.totalBytes > 0) ?
        (static_cast<double>(snap.memory.usedBytes) / snap.memory.totalBytes * 100.0) : 0.0;
      ss << L"," << snap.memory.usedBytes << L"," << snap.memory.totalBytes
         << L"," << snap.memory.availBytes << L"," << pct;
    }
    if (opts.includeGpu) {
      ss << L"," << snap.gpu.pct << L"," << snap.gpu.tempC << L"," << snap.gpu.powerWatts
         << L"," << snap.gpu.vramUsedBytes << L"," << snap.gpu.vramTotalBytes;
    }
    if (opts.includeStorage) {
      ss << L"," << snap.storage.readBytesPerSec << L"," << snap.storage.writeBytesPerSec
         << L"," << snap.storage.totalBytes << L"," << snap.storage.freeBytes
         << L"," << snap.storage.queueLength;
    }
    if (opts.includeNetwork) {
      ss << L"," << snap.network.upBytesPerSec << L"," << snap.network.downBytesPerSec
         << L"," << snap.network.inboundConnections << L"," << snap.network.outboundConnections
         << L"," << snap.network.pingRttMs;
    }
    if (opts.includeProcesses) {
      ss << L"," << snap.processes.count << L"," << snap.processes.threadCount
         << L"," << snap.processes.handleCount;
    }
    if (opts.includeThermal) {
      ss << L"," << snap.thermal.cpuCoreTempC << L"," << snap.thermal.fanCount
         << L"," << snap.thermal.cpuThrottling;
    }
    if (opts.includePower) {
      ss << L"," << snap.power.acLineStatus << L"," << snap.power.batteryFlag
         << L"," << snap.power.batteryChargePercent << L"," << snap.power.batteryCycleCount;
    }
    if (opts.includeSecurity) {
      ss << L"," << snap.security.unsignedDriverCount << L"," << snap.security.suspiciousScriptHosts
         << L"," << snap.security.lsassAccessCount;
    }
    ss << L"\n";
    return ss.str();
  }

  std::wstring ToText(const SystemSnapshot& snap, const ExportOptions& opts) {
    std::wstringstream ss;
    ss << L"=== MONIX SNAPSHOT ===" << L"\n";
    ss << L"ID: " << snap.id << L"\n";
    ss << L"Host: " << snap.host << L"\n";
    ss << L"Uptime: " << snap.uptimeSeconds << L"s\n\n";
    if (opts.includeCpu) {
      ss << L"[CPU] " << snap.cpu.pct << L"% | " << snap.cpu.cores << L" cores | "
         << snap.cpu.logicalCpus << L" logical\n";
    }
    if (opts.includeMemory) {
      double pct = (snap.memory.totalBytes > 0) ?
        (static_cast<double>(snap.memory.usedBytes) / snap.memory.totalBytes * 100.0) : 0.0;
      ss << L"[RAM] " << pct << L"% | " << (snap.memory.usedBytes / (1024*1024*1024))
         << L"GB / " << (snap.memory.totalBytes / (1024*1024*1024)) << L"GB\n";
    }
    if (opts.includeGpu && snap.gpu.pctValid) {
      ss << L"[GPU] " << snap.gpu.pct << L"% | " << snap.gpu.tempC << L"C | "
         << snap.gpu.powerWatts << L"W\n";
    }
    if (opts.includeStorage) {
      ss << L"[STOR] R:" << (snap.storage.readBytesPerSec / (1024*1024))
         << L" MB/s W:" << (snap.storage.writeBytesPerSec / (1024*1024)) << L" MB/s\n";
    }
    if (opts.includeNetwork) {
      ss << L"[NET] Up:" << (snap.network.upBytesPerSec / 1024)
         << L" KB/s Down:" << (snap.network.downBytesPerSec / 1024)
         << L" KB/s RTT:" << snap.network.pingRttMs << L"ms\n";
    }
    if (opts.includeProcesses) {
      ss << L"[PROC] " << snap.processes.count << L" procs | "
         << snap.processes.threadCount << L" threads\n";
    }
    if (opts.includeThermal) {
      ss << L"[THERM] CPU:" << snap.thermal.cpuCoreTempC << L"C | Fans:"
         << snap.thermal.fanCount << L"\n";
    }
    if (opts.includePower) {
      ss << L"[PWR] AC:" << snap.power.acLineStatus << L" | Bat:"
         << snap.power.batteryChargePercent << L"%\n";
    }
    if (opts.includeSecurity) {
      ss << L"[SEC] Unsigned:" << snap.security.unsignedDriverCount
         << L" | Suspicious:" << snap.security.suspiciousScriptHosts << L"\n";
    }
    return ss.str();
  }

  std::wstring ToHtml(const SystemSnapshot& snap, const ExportOptions& opts) {
    std::wstringstream ss;
    ss << L"<!DOCTYPE html><html><head><meta charset=\"utf-8\">";
    ss << L"<title>Monix Snapshot " << snap.id << L"</title>";
    ss << L"<style>";
    ss << L"body{font-family:monospace;background:#1a1a2e;color:#0f0;margin:20px;}";
    ss << L"h1{color:#0ff;border-bottom:2px solid #0ff;padding-bottom:8px;}";
    ss << L"h2{color:#0f0;margin-top:16px;}";
    ss << L".metric{margin:4px 0;}";
    ss << L".label{color:#888;display:inline-block;width:120px;}";
    ss << L".value{color:#0f0;font-weight:bold;}";
    ss << L".warn{color:#ff0;}";
    ss << L".crit{color:#f00;}";
    ss << L"table{border-collapse:collapse;margin:8px 0;}";
    ss << L"td,th{border:1px solid #333;padding:4px 8px;text-align:left;}";
    ss << L"th{background:#222;}";
    ss << L"</style></head><body>";
    ss << L"<h1>MONIX SNAPSHOT #" << snap.id << L"</h1>";
    ss << L"<p>Host: " << EscapeHtml(snap.host) << L" | Uptime: " << snap.uptimeSeconds << L"s</p>";

    if (opts.includeCpu) {
      ss << L"<h2>CPU</h2>";
      ss << L"<div class=\"metric\"><span class=\"label\">Usage:</span><span class=\"value\">"
         << snap.cpu.pct << L"%</span></div>";
      ss << L"<div class=\"metric\"><span class=\"label\">Cores:</span><span class=\"value\">"
         << snap.cpu.cores << L" / " << snap.cpu.logicalCpus << L" logical</span></div>";
    }
    if (opts.includeMemory) {
      double pct = (snap.memory.totalBytes > 0) ?
        (static_cast<double>(snap.memory.usedBytes) / snap.memory.totalBytes * 100.0) : 0.0;
      const wchar_t* cls = (pct > 90) ? L"crit" : (pct > 70) ? L"warn" : L"value";
      ss << L"<h2>Memory</h2>";
      ss << L"<div class=\"metric\"><span class=\"label\">Usage:</span><span class=\"" << cls << L"\">"
         << pct << L"%</span></div>";
    }
    if (opts.includeNetwork) {
      ss << L"<h2>Network</h2>";
      ss << L"<div class=\"metric\"><span class=\"label\">Upload:</span><span class=\"value\">"
         << (snap.network.upBytesPerSec / 1024) << L" KB/s</span></div>";
      ss << L"<div class=\"metric\"><span class=\"label\">Download:</span><span class=\"value\">"
         << (snap.network.downBytesPerSec / 1024) << L" KB/s</span></div>";
    }
    ss << L"</body></html>";
    return ss.str();
  }

  std::wstring ProcessesToJson(const std::deque<ProcessRecord>& records) {
    std::wstringstream ss;
    ss << L"[\n";
    bool first = true;
    for (const auto& r : records) {
      if (!first) ss << L",\n";
      first = false;
      ss << L"  {\"pid\":" << r.pid << L",\"name\":\"" << EscapeJson(r.name)
         << L"\",\"peakCpu\":" << r.peakCpu
         << L",\"avgCpu\":" << r.avgCpu
         << L",\"peakRam\":" << r.peakRam
         << L",\"crashCount\":" << r.crashCount << L"}";
    }
    ss << L"\n]";
    return ss.str();
  }

  std::wstring ProcessesToCsv(const std::deque<ProcessRecord>& records) {
    std::wstringstream ss;
    ss << L"pid,name,peakCpu,avgCpu,peakRam,crashCount\n";
    for (const auto& r : records) {
      ss << r.pid << L"," << EscapeCsvField(r.name) << L"," << r.peakCpu << L"," << r.avgCpu
         << L"," << r.peakRam << L"," << r.crashCount << L"\n";
    }
    return ss.str();
  }

  std::wstring ProcessesToText(const std::deque<ProcessRecord>& records) {
    std::wstringstream ss;
    ss << L"=== PROCESS HISTORY (" << records.size() << L" records) ===\n";
    for (const auto& r : records) {
      ss << L"PID " << r.pid << L" " << r.name
         << L" | peakCPU:" << r.peakCpu << L"% avgCPU:" << r.avgCpu
         << L"% peakRAM:" << (r.peakRam / 1048576) << L"MB crashes:" << r.crashCount << L"\n";
    }
    return ss.str();
  }

  std::wstring NetworkToJson(const std::deque<NetworkSample>& samples) {
    std::wstringstream ss;
    ss << L"[\n";
    bool first = true;
    for (const auto& s : samples) {
      if (!first) ss << L",\n";
      first = false;
      ss << L"  {\"ts\":" << s.timestampNs << L",\"upKBps\":" << s.upKbps
         << L",\"downKBps\":" << s.downKbps << L",\"rttMs\":" << s.rttMs
         << L",\"conns\":" << s.activeConns << L"}";
    }
    ss << L"\n]";
    return ss.str();
  }

  std::wstring NetworkToCsv(const std::deque<NetworkSample>& samples) {
    std::wstringstream ss;
    ss << L"timestampNs,upKBps,downKBps,rttMs,activeConns\n";
    for (const auto& s : samples) {
      ss << s.timestampNs << L"," << s.upKbps << L"," << s.downKbps
         << L"," << s.rttMs << L"," << s.activeConns << L"\n";
    }
    return ss.str();
  }

  std::wstring NetworkToText(const std::deque<NetworkSample>& samples) {
    std::wstringstream ss;
    ss << L"=== NETWORK HISTORY (" << samples.size() << L" samples) ===\n";
    for (const auto& s : samples) {
      ss << L"Up:" << s.upKbps << L"KB/s Down:" << s.downKbps << L"KB/s RTT:"
         << s.rttMs << L"ms Conns:" << s.activeConns << L"\n";
    }
    return ss.str();
  }

  std::wstring TimelineToJson(const std::vector<TimelineEntry>& entries) {
    std::wstringstream ss;
    ss << L"[\n";
    bool first = true;
    for (const auto& e : entries) {
      if (!first) ss << L",\n";
      first = false;
      ss << L"  {\"ts\":" << e.timestampNs << L",\"label\":\"" << EscapeJson(e.label)
         << L"\",\"detail\":\"" << EscapeJson(e.detail)
         << L"\",\"severity\":\"" << static_cast<int>(e.severity) << L"\"}";
    }
    ss << L"\n]";
    return ss.str();
  }

  std::wstring TimelineToCsv(const std::vector<TimelineEntry>& entries) {
    std::wstringstream ss;
    ss << L"timestampNs,label,detail,severity\n";
    for (const auto& e : entries) {
      ss << e.timestampNs << L"," << EscapeCsvField(e.label) << L"," << EscapeCsvField(e.detail)
         << L"," << static_cast<int>(e.severity) << L"\n";
    }
    return ss.str();
  }

  std::wstring TimelineToText(const std::vector<TimelineEntry>& entries) {
    std::wstringstream ss;
    ss << L"=== TIMELINE (" << entries.size() << L" entries) ===\n";
    for (const auto& e : entries) {
      ss << L"[" << static_cast<int>(e.severity) << L"] " << e.label << L": " << e.detail << L"\n";
    }
    return ss.str();
  }
};

}
