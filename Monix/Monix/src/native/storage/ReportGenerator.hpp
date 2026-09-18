#pragma once

#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

#include "../core/snapshot/SystemSnapshot.hpp"
#include "../core/history/ProcessHistory.hpp"
#include "../core/history/NetworkHistory.hpp"
#include "../core/history/HardwareHistory.hpp"
#include "../core/diagnostics/DiagnosticsEngine.hpp"
#include "../core/anomaly/AnomalyDetector.hpp"

namespace monix {

struct ReportSection {
  std::wstring title;
  std::wstring content;
  int severity = 0;
};

struct SystemReport {
  uint64_t timestampNs = 0;
  std::wstring host;
  int overallScore = 100;
  int cpuScore = 100;
  int memoryScore = 100;
  int storageScore = 100;
  int networkScore = 100;
  int securityScore = 100;
  int reliabilityScore = 100;
  std::vector<ReportSection> sections;
  std::vector<std::wstring> recommendations;
  std::vector<std::wstring> warnings;
  std::vector<std::wstring> criticals;
};

class ReportGenerator {
public:
  SystemReport Generate(const SystemSnapshot& snap,
                        const std::vector<DiagnosticCheck>& diagnostics) {
    SystemReport report;
    report.timestampNs = snap.timestampNs;
    report.host = snap.host;

    ReportCpu(snap, report);
    ReportMemory(snap, report);
    ReportStorage(snap, report);
    ReportNetwork(snap, report);
    ReportProcesses(snap, report);
    ReportThermal(snap, report);
    ReportPower(snap, report);
    ReportSecurity(snap, report);
    ReportDiagnostics(diagnostics, report);

    report.overallScore = static_cast<int>((report.cpuScore + report.memoryScore +
      report.storageScore + report.networkScore + report.securityScore +
      report.reliabilityScore) / 6.0);

    return report;
  }

  std::wstring ToHtml(const SystemReport& report) {
    std::wstringstream ss;
    ss << L"<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n";
    ss << L"<meta charset=\"utf-8\">\n";
    ss << L"<title>Monix System Report — " << report.host << L"</title>\n";
    ss << L"<style>\n";
    ss << L"* { box-sizing: border-box; margin: 0; padding: 0; }\n";
    ss << L"body { font-family: 'Consolas', monospace; background: #0a0a1a; color: #c0c0c0; padding: 24px; }\n";
    ss << L"h1 { color: #00ffff; font-size: 20px; border-bottom: 2px solid #00ffff; padding-bottom: 8px; margin-bottom: 16px; }\n";
    ss << L"h2 { color: #00ff00; font-size: 16px; margin-top: 20px; margin-bottom: 8px; }\n";
    ss << L".score-box { display: inline-block; width: 80px; height: 80px; border: 2px solid #333; text-align: center; line-height: 80px; font-size: 24px; font-weight: bold; margin: 4px; }\n";
    ss << L".score-green { border-color: #00ff00; color: #00ff00; }\n";
    ss << L".score-yellow { border-color: #ffff00; color: #ffff00; }\n";
    ss << L".score-red { border-color: #ff0000; color: #ff0000; }\n";
    ss << L".metric { margin: 3px 0; }\n";
    ss << L".label { color: #888; display: inline-block; width: 140px; }\n";
    ss << L".val { color: #0f0; }\n";
    ss << L".warn { color: #ff0; }\n";
    ss << L".crit { color: #f00; }\n";
    ss << L".section { background: #111; border: 1px solid #222; padding: 12px; margin: 8px 0; border-radius: 4px; }\n";
    ss << L".rec { color: #00aaff; margin: 2px 0; padding-left: 12px; }\n";
    ss << L".warn-item { color: #ffaa00; margin: 2px 0; padding-left: 12px; }\n";
    ss << L".crit-item { color: #ff4444; margin: 2px 0; padding-left: 12px; }\n";
    ss << L"</style>\n</head>\n<body>\n";

    ss << L"<h1>MONIX SYSTEM REPORT</h1>\n";
    ss << L"<p>Host: " << report.host << L"</p>\n";

    ss << L"<div style=\"margin:16px 0;\">\n";
    ss << ScoreBox(L"Overall", report.overallScore);
    ss << ScoreBox(L"CPU", report.cpuScore);
    ss << ScoreBox(L"RAM", report.memoryScore);
    ss << ScoreBox(L"Storage", report.storageScore);
    ss << ScoreBox(L"Network", report.networkScore);
    ss << ScoreBox(L"Security", report.securityScore);
    ss << L"</div>\n";

    for (const auto& section : report.sections) {
      ss << L"<div class=\"section\">\n";
      ss << L"<h2>" << section.title << L"</h2>\n";
      ss << section.content;
      ss << L"</div>\n";
    }

    if (!report.recommendations.empty()) {
      ss << L"<div class=\"section\">\n<h2>Recommendations</h2>\n";
      for (const auto& r : report.recommendations) {
        ss << L"<div class=\"rec\">" << r << L"</div>\n";
      }
      ss << L"</div>\n";
    }

    if (!report.warnings.empty()) {
      ss << L"<div class=\"section\">\n<h2>Warnings</h2>\n";
      for (const auto& w : report.warnings) {
        ss << L"<div class=\"warn-item\">" << w << L"</div>\n";
      }
      ss << L"</div>\n";
    }

    if (!report.criticals.empty()) {
      ss << L"<div class=\"section\">\n<h2>Critical Issues</h2>\n";
      for (const auto& c : report.criticals) {
        ss << L"<div class=\"crit-item\">" << c << L"</div>\n";
      }
      ss << L"</div>\n";
    }

    ss << L"</body>\n</html>";
    return ss.str();
  }

  std::wstring ToText(const SystemReport& report) {
    std::wstringstream ss;
    ss << L"=== MONIX SYSTEM REPORT ===\n";
    ss << L"Host: " << report.host << L"\n";
    ss << L"Overall Score: " << report.overallScore << L"/100\n";
    ss << L"CPU: " << report.cpuScore << L" | RAM: " << report.memoryScore
       << L" | Storage: " << report.storageScore << L" | Network: " << report.networkScore
       << L" | Security: " << report.securityScore << L"\n\n";
    for (const auto& s : report.sections) {
      ss << L"--- " << s.title << L" ---\n" << s.content << L"\n";
    }
    if (!report.recommendations.empty()) {
      ss << L"\nRecommendations:\n";
      for (const auto& r : report.recommendations) ss << L"  * " << r << L"\n";
    }
    return ss.str();
  }

private:
  std::wstring ScoreBox(const wchar_t* label, int score) {
    std::wstringstream ss;
    const wchar_t* cls = (score >= 70) ? L"score-green" : (score >= 40) ? L"score-yellow" : L"score-red";
    ss << L"<div class=\"score-box " << cls << L"\">" << score << L"</div>\n";
    ss << L"<div style=\"text-align:center;font-size:11px;color:#888;margin-bottom:8px;\">"
       << label << L"</div>\n";
    return ss.str();
  }

  void ReportCpu(const SystemSnapshot& snap, SystemReport& report) {
    std::wstringstream ss;
    ss << L"<div class=\"metric\"><span class=\"label\">Usage:</span>"
       << L"<span class=\"val\">" << snap.cpu.pct << L"%</span></div>\n";
    ss << L"<div class=\"metric\"><span class=\"label\">Cores:</span>"
       << L"<span class=\"val\">" << snap.cpu.cores << L"</span></div>\n";
    ss << L"<div class=\"metric\"><span class=\"label\">Logical:</span>"
       << L"<span class=\"val\">" << snap.cpu.logicalCpus << L"</span></div>\n";
    ss << L"<div class=\"metric\"><span class=\"label\">Kernel Time:</span>"
       << L"<span class=\"val\">" << snap.cpu.kernelTimePct << L"%</span></div>\n";
    ReportSection section;
    section.title = L"CPU";
    section.content = ss.str();
    report.sections.push_back(section);

    report.cpuScore = (snap.cpu.pct < 80) ? 100 : (snap.cpu.pct < 95) ? 60 : 20;
    if (snap.cpu.pct > 90) report.warnings.push_back(L"CPU usage above 90%");
  }

  void ReportMemory(const SystemSnapshot& snap, SystemReport& report) {
    double pct = (snap.memory.totalBytes > 0) ?
      (static_cast<double>(snap.memory.usedBytes) / snap.memory.totalBytes * 100.0) : 0.0;
    std::wstringstream ss;
    ss << L"<div class=\"metric\"><span class=\"label\">Usage:</span>"
       << L"<span class=\"val\">" << pct << L"%</span></div>\n";
    ss << L"<div class=\"metric\"><span class=\"label\">Used:</span>"
       << L"<span class=\"val\">" << (snap.memory.usedBytes / (1024*1024*1024)) << L" GB</span></div>\n";
    ss << L"<div class=\"metric\"><span class=\"label\">Total:</span>"
       << L"<span class=\"val\">" << (snap.memory.totalBytes / (1024*1024*1024)) << L" GB</span></div>\n";
    ReportSection section;
    section.title = L"Memory";
    section.content = ss.str();
    report.sections.push_back(section);

    report.memoryScore = (pct < 80) ? 100 : (pct < 92) ? 60 : 20;
    if (pct > 90) report.warnings.push_back(L"Memory usage above 90%");
    if (pct > 95) report.criticals.push_back(L"Memory usage critical — system may OOM");
  }

  void ReportStorage(const SystemSnapshot& snap, SystemReport& report) {
    double freePct = (snap.storage.totalBytes > 0) ?
      (static_cast<double>(snap.storage.freeBytes) / snap.storage.totalBytes * 100.0) : 0.0;
    std::wstringstream ss;
    ss << L"<div class=\"metric\"><span class=\"label\">Read:</span>"
       << L"<span class=\"val\">" << (snap.storage.readBytesPerSec / (1024*1024)) << L" MB/s</span></div>\n";
    ss << L"<div class=\"metric\"><span class=\"label\">Write:</span>"
       << L"<span class=\"val\">" << (snap.storage.writeBytesPerSec / (1024*1024)) << L" MB/s</span></div>\n";
    ss << L"<div class=\"metric\"><span class=\"label\">Free:</span>"
       << L"<span class=\"val\">" << freePct << L"%</span></div>\n";
    ReportSection section;
    section.title = L"Storage";
    section.content = ss.str();
    report.sections.push_back(section);

    report.storageScore = (freePct > 15) ? 100 : (freePct > 5) ? 60 : 20;
    if (freePct < 10) report.warnings.push_back(L"Disk free space below 10%");
    if (freePct < 3) report.criticals.push_back(L"Disk critically low on space");
  }

  void ReportNetwork(const SystemSnapshot& snap, SystemReport& report) {
    std::wstringstream ss;
    ss << L"<div class=\"metric\"><span class=\"label\">Upload:</span>"
       << L"<span class=\"val\">" << (snap.network.upBytesPerSec / 1024) << L" KB/s</span></div>\n";
    ss << L"<div class=\"metric\"><span class=\"label\">Download:</span>"
       << L"<span class=\"val\">" << (snap.network.downBytesPerSec / 1024) << L" KB/s</span></div>\n";
    ss << L"<div class=\"metric\"><span class=\"label\">RTT:</span>"
       << L"<span class=\"val\">" << snap.network.pingRttMs << L" ms</span></div>\n";
    ss << L"<div class=\"metric\"><span class=\"label\">Inbound:</span>"
       << L"<span class=\"val\">" << snap.network.inboundConnections << L"</span></div>\n";
    ss << L"<div class=\"metric\"><span class=\"label\">Outbound:</span>"
       << L"<span class=\"val\">" << snap.network.outboundConnections << L"</span></div>\n";
    ReportSection section;
    section.title = L"Network";
    section.content = ss.str();
    report.sections.push_back(section);

    report.networkScore = (snap.network.pingRttMs < 100) ? 100 :
                          (snap.network.pingRttMs < 300) ? 60 : 20;
    if (snap.network.tcpRetransmits > 100) report.warnings.push_back(L"High TCP retransmit count");
  }

  void ReportProcesses(const SystemSnapshot& snap, SystemReport& report) {
    std::wstringstream ss;
    ss << L"<div class=\"metric\"><span class=\"label\">Count:</span>"
       << L"<span class=\"val\">" << snap.processes.count << L"</span></div>\n";
    ss << L"<div class=\"metric\"><span class=\"label\">Threads:</span>"
       << L"<span class=\"val\">" << snap.processes.threadCount << L"</span></div>\n";
    ss << L"<div class=\"metric\"><span class=\"label\">Handles:</span>"
       << L"<span class=\"val\">" << snap.processes.handleCount << L"</span></div>\n";
    ReportSection section;
    section.title = L"Processes";
    section.content = ss.str();
    report.sections.push_back(section);
  }

  void ReportThermal(const SystemSnapshot& snap, SystemReport& report) {
    std::wstringstream ss;
    ss << L"<div class=\"metric\"><span class=\"label\">CPU Temp:</span>"
       << L"<span class=\"val\">" << snap.thermal.cpuCoreTempC << L" C</span></div>\n";
    ss << L"<div class=\"metric\"><span class=\"label\">Fans:</span>"
       << L"<span class=\"val\">" << snap.thermal.fanCount << L"</span></div>\n";
    ss << L"<div class=\"metric\"><span class=\"label\">Throttling:</span>"
       << L"<span class=\"val\">" << snap.thermal.cpuThrottling << L"</span></div>\n";
    ReportSection section;
    section.title = L"Thermal";
    section.content = ss.str();
    report.sections.push_back(section);

    if (snap.thermal.cpuCoreTempC > 90) report.criticals.push_back(L"CPU temperature above 90C");
    else if (snap.thermal.cpuCoreTempC > 80) report.warnings.push_back(L"CPU temperature above 80C");
  }

  void ReportPower(const SystemSnapshot& snap, SystemReport& report) {
    bool hasBattery = (snap.power.batteryFlag != 128);
    std::wstringstream ss;
    ss << L"<div class=\"metric\"><span class=\"label\">AC:</span>"
       << L"<span class=\"val\">" << (snap.power.acLineStatus == 1 ? L"Connected" : L"Battery") << L"</span></div>\n";
    if (hasBattery) {
      ss << L"<div class=\"metric\"><span class=\"label\">Battery:</span>"
         << L"<span class=\"val\">" << snap.power.batteryChargePercent << L"%</span></div>\n";
      ss << L"<div class=\"metric\"><span class=\"label\">Wear:</span>"
         << L"<span class=\"val\">" << snap.power.batteryWearLevel << L"%</span></div>\n";
      ss << L"<div class=\"metric\"><span class=\"label\">Cycles:</span>"
         << L"<span class=\"val\">" << snap.power.batteryCycleCount << L"</span></div>\n";
    }
    ReportSection section;
    section.title = L"Power";
    section.content = ss.str();
    report.sections.push_back(section);

    if (hasBattery && snap.power.batteryChargePercent < 15 && snap.power.acLineStatus != 1)
      report.criticals.push_back(L"Battery critically low");
  }

  void ReportSecurity(const SystemSnapshot& snap, SystemReport& report) {
    std::wstringstream ss;
    ss << L"<div class=\"metric\"><span class=\"label\">Unsigned Drivers:</span>"
       << L"<span class=\"val\">" << snap.security.unsignedDriverCount << L"</span></div>\n";
    ss << L"<div class=\"metric\"><span class=\"label\">Suspicious Scripts:</span>"
       << L"<span class=\"val\">" << snap.security.suspiciousScriptHosts << L"</span></div>\n";
    ss << L"<div class=\"metric\"><span class=\"label\">LSASS Access:</span>"
       << L"<span class=\"val\">" << snap.security.lsassAccessCount << L"</span></div>\n";
    ReportSection section;
    section.title = L"Security";
    section.content = ss.str();
    report.sections.push_back(section);

    report.securityScore = 100;
    if (snap.security.lsassAccessCount > 0) {
      report.securityScore -= 40;
      report.criticals.push_back(L"LSASS access detected — possible credential theft");
    }
    if (snap.security.suspiciousScriptHosts > 0) {
      report.securityScore -= 20;
      report.warnings.push_back(L"Suspicious script host activity detected");
    }
    if (snap.security.unsignedDriverCount > 0) {
      report.securityScore -= 10;
      report.warnings.push_back(L"Unsigned drivers loaded");
    }
    if (report.securityScore < 0) report.securityScore = 0;
    report.reliabilityScore = (report.cpuScore + report.memoryScore + report.storageScore) / 3;
  }

  void ReportDiagnostics(const std::vector<DiagnosticCheck>& diagnostics, SystemReport& report) {
    for (const auto& check : diagnostics) {
      if (!check.passed) {
        std::wstring entry = check.name + L": " + check.detail;
        if (check.severity >= 4) report.criticals.push_back(entry);
        else if (check.severity >= 3) report.warnings.push_back(entry);
        for (const auto& rec : check.recommendations) {
          report.recommendations.push_back(rec);
        }
      }
    }
  }
};

}
