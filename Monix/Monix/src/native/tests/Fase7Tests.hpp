#pragma once

#include <cassert>
#include <cstdio>
#include <string>

#include "../core/ActionExecutor.hpp"
#include "../core/Exporter.hpp"
#include "../storage/ReportGenerator.hpp"

namespace monix::tests {

inline void TestActionExecutorRegistry() {
  printf("  TestActionExecutorRegistry... ");

  ActionExecutor executor;
  auto actions = executor.AvailableActions();
  assert(actions.size() >= 12);

  bool foundKill = false;
  bool foundBlock = false;
  bool foundDiagnostic = false;
  for (const auto& a : actions) {
    if (a.type == ActionType::KillProcess) foundKill = true;
    if (a.type == ActionType::BlockNetwork) foundBlock = true;
    if (a.type == ActionType::RunDiagnostic) foundDiagnostic = true;
  }
  assert(foundKill);
  assert(foundBlock);
  assert(foundDiagnostic);

  printf("OK\n");
}

inline void TestActionExecutorExecute() {
  printf("  TestActionExecutorExecute... ");

  ActionExecutor executor;
  bool handlerCalled = false;
  executor.RegisterAction(ActionType::CreateSnapshot, [&](const ActionRequest& req) -> ActionResult {
    handlerCalled = true;
    ActionResult result;
    result.requestId = req.id;
    result.status = ActionStatus::Completed;
    result.message = L"Snapshot created";
    result.durationMs = 1.5;
    return result;
  });

  ActionRequest request;
  request.id = 42;
  request.timestampNs = 1000000000ULL;
  request.type = ActionType::CreateSnapshot;
  request.description = L"Force snapshot";

  ActionResult result = executor.Execute(request);
  assert(handlerCalled);
  assert(result.status == ActionStatus::Completed);
  assert(result.requestId == 42);
  assert(result.message == L"Snapshot created");
  assert(result.durationMs > 0.0);

  printf("OK\n");
}

inline void TestActionExecutorRateLimit() {
  printf("  TestActionExecutorRateLimit... ");

  ActionExecutor executor;
  executor.RegisterAction(ActionType::KillProcess, [](const ActionRequest& req) -> ActionResult {
    ActionResult result;
    result.requestId = req.id;
    result.status = ActionStatus::Completed;
    return result;
  });

  for (int i = 0; i < 5; i++) {
    ActionRequest req;
    req.id = i;
    req.type = ActionType::KillProcess;
    ActionResult result = executor.Execute(req);
    assert(result.status == ActionStatus::Completed);
  }

  ActionRequest denied;
  denied.id = 99;
  denied.type = ActionType::KillProcess;
  ActionResult result = executor.Execute(denied);
  assert(result.status == ActionStatus::Denied);

  printf("OK\n");
}

inline void TestActionExecutorHistory() {
  printf("  TestActionExecutorHistory... ");

  ActionExecutor executor;
  executor.RegisterAction(ActionType::RunDiagnostic, [](const ActionRequest& req) -> ActionResult {
    ActionResult r;
    r.requestId = req.id;
    r.status = ActionStatus::Completed;
    return r;
  });
  executor.RegisterAction(ActionType::RunScram, [](const ActionRequest& req) -> ActionResult {
    ActionResult r;
    r.requestId = req.id;
    r.status = ActionStatus::Failed;
    return r;
  });

  for (int i = 0; i < 3; i++) {
    ActionRequest req;
    req.id = i;
    req.type = ActionType::RunDiagnostic;
    executor.Execute(req);
  }
  for (int i = 0; i < 2; i++) {
    ActionRequest req;
    req.id = i + 10;
    req.type = ActionType::RunScram;
    executor.Execute(req);
  }

  assert(executor.ExecutedCount() == 5);
  assert(executor.SuccessCount() == 3);
  assert(executor.FailedCount() == 2);

  executor.ResetRateLimiters();
  assert(executor.ExecutedCount() == 5);

  printf("OK\n");
}

inline void TestActionExecutorUnknownType() {
  printf("  TestActionExecutorUnknownType... ");

  ActionExecutor executor;
  ActionRequest request;
  request.id = 1;
  request.type = ActionType::Custom;

  ActionResult result = executor.Execute(request);
  assert(result.status == ActionStatus::Failed);
  assert(result.message.find(L"No handler") != std::wstring::npos);

  printf("OK\n");
}

inline void TestExporterSnapshotJson() {
  printf("  TestExporterSnapshotJson... ");

  Exporter exporter;
  SystemSnapshot snap;
  snap.id = 100;
  snap.timestampNs = 5000000000ULL;
  snap.host = L"TEST-HOST";
  snap.cpu.pct = 75.0;
  snap.cpu.cores = 8;
  snap.memory.usedBytes = 8ULL * 1024 * 1024 * 1024;
  snap.memory.totalBytes = 16ULL * 1024 * 1024 * 1024;

  ExportOptions opts;
  opts.format = ExportFormat::Json;
  ExportResult result = exporter.ExportSnapshot(snap, opts);

  assert(result.success);
  assert(result.format == L"json");
  assert(result.fieldCount > 0);
  assert(result.content.find(L"\"id\": 100") != std::wstring::npos);
  assert(result.content.find(L"TEST-HOST") != std::wstring::npos);
  assert(result.content.find(L"\"cpu\"") != std::wstring::npos);

  printf("OK\n");
}

inline void TestExporterSnapshotCsv() {
  printf("  TestExporterSnapshotCsv... ");

  Exporter exporter;
  SystemSnapshot snap;
  snap.id = 1;
  snap.cpu.pct = 50.0;

  ExportOptions opts;
  opts.format = ExportFormat::Csv;
  ExportResult result = exporter.ExportSnapshot(snap, opts);

  assert(result.success);
  assert(result.format == L"csv");
  assert(result.content.find(L"id,timestampNs") != std::wstring::npos);

  printf("OK\n");
}

inline void TestExporterSnapshotText() {
  printf("  TestExporterSnapshotText... ");

  Exporter exporter;
  SystemSnapshot snap;
  snap.id = 1;
  snap.cpu.pct = 50.0;

  ExportOptions opts;
  opts.format = ExportFormat::Text;
  ExportResult result = exporter.ExportSnapshot(snap, opts);

  assert(result.success);
  assert(result.format == L"text");
  assert(result.content.find(L"MONIX SNAPSHOT") != std::wstring::npos);

  printf("OK\n");
}

inline void TestExporterSelectiveFields() {
  printf("  TestExporterSelectiveFields... ");

  Exporter exporter;
  SystemSnapshot snap;
  snap.id = 1;

  ExportOptions opts;
  opts.format = ExportFormat::Json;
  opts.includeCpu = false;
  opts.includeMemory = false;
  opts.includeGpu = false;
  opts.includeNetwork = false;
  ExportResult result = exporter.ExportSnapshot(snap, opts);

  assert(result.success);
  assert(result.content.find(L"\"cpu\"") == std::wstring::npos);
  assert(result.content.find(L"\"memory\"") == std::wstring::npos);
  assert(result.content.find(L"\"gpu\"") == std::wstring::npos);
  assert(result.content.find(L"\"network\"") == std::wstring::npos);

  printf("OK\n");
}

inline void TestExporterProcessHistory() {
  printf("  TestExporterProcessHistory... ");

  Exporter exporter;
  std::deque<ProcessRecord> records;
  ProcessRecord r1;
  r1.pid = 100;
  r1.name = L"test.exe";
  r1.peakCpu = 25.0;
  records.push_back(r1);

  ExportOptions opts;
  opts.format = ExportFormat::Json;
  ExportResult result = exporter.ExportProcessHistory(records, opts);

  assert(result.success);
  assert(result.entryCount == 1);
  assert(result.content.find(L"\"pid\":100") != std::wstring::npos);
  assert(result.content.find(L"test.exe") != std::wstring::npos);

  printf("OK\n");
}

inline void TestExporterNetworkHistory() {
  printf("  TestExporterNetworkHistory... ");

  Exporter exporter;
  std::deque<NetworkSample> samples;
  NetworkSample s1;
  s1.upKbps = 500.0;
  s1.downKbps = 2000.0;
  s1.rttMs = 25.0;
  samples.push_back(s1);

  ExportOptions opts;
  opts.format = ExportFormat::Csv;
  ExportResult result = exporter.ExportNetworkHistory(samples, opts);

  assert(result.success);
  assert(result.entryCount == 1);
  assert(result.content.find(L"timestampNs") != std::wstring::npos);
  assert(result.content.find(L"500") != std::wstring::npos);

  printf("OK\n");
}

inline void TestExporterHtml() {
  printf("  TestExporterHtml... ");

  Exporter exporter;
  SystemSnapshot snap;
  snap.id = 1;

  ExportOptions opts;
  opts.format = ExportFormat::Html;
  ExportResult result = exporter.ExportSnapshot(snap, opts);

  assert(result.success);
  assert(result.format == L"html");
  assert(result.content.find(L"<!DOCTYPE html>") != std::wstring::npos);

  printf("OK\n");
}

inline void TestReportGenerator() {
  printf("  TestReportGenerator... ");

  ReportGenerator generator;
  SystemSnapshot snap;
  snap.id = 1;
  snap.host = L"TEST";
  snap.cpu.pct = 50.0;
  snap.cpu.cores = 8;
  snap.memory.usedBytes = 8ULL * 1024 * 1024 * 1024;
  snap.memory.totalBytes = 16ULL * 1024 * 1024 * 1024;
  snap.network.pingRttMs = 25;

  std::vector<DiagnosticCheck> diagnostics;
  SystemReport report = generator.Generate(snap, diagnostics);

  assert(report.host == L"TEST");
  assert(report.overallScore > 0);
  assert(report.overallScore <= 100);
  assert(report.sections.size() >= 6);
  assert(report.cpuScore > 0);
  assert(report.memoryScore > 0);

  printf("OK\n");
}

inline void TestReportGeneratorHtml() {
  printf("  TestReportGeneratorHtml... ");

  ReportGenerator generator;
  SystemSnapshot snap;
  snap.id = 1;
  snap.host = L"TEST";
  snap.cpu.pct = 50.0;
  snap.memory.usedBytes = 8ULL * 1024 * 1024 * 1024;
  snap.memory.totalBytes = 16ULL * 1024 * 1024 * 1024;

  std::vector<DiagnosticCheck> diagnostics;
  SystemReport report = generator.Generate(snap, diagnostics);
  std::wstring html = generator.ToHtml(report);

  assert(html.find(L"<!DOCTYPE html>") != std::wstring::npos);
  assert(html.find(L"MONIX SYSTEM REPORT") != std::wstring::npos);
  assert(html.find(L"TEST") != std::wstring::npos);

  printf("OK\n");
}

inline void TestReportGeneratorCriticals() {
  printf("  TestReportGeneratorCriticals... ");

  ReportGenerator generator;
  SystemSnapshot snap;
  snap.id = 1;
  snap.host = L"TEST";
  snap.cpu.pct = 95.0;
  snap.memory.usedBytes = 15ULL * 1024 * 1024 * 1024;
  snap.memory.totalBytes = 16ULL * 1024 * 1024 * 1024;
  snap.security.lsassAccessCount = 3;

  std::vector<DiagnosticCheck> diagnostics;
  SystemReport report = generator.Generate(snap, diagnostics);

  assert(report.overallScore < 50);
  assert(!report.criticals.empty());
  bool foundLsass = false;
  for (const auto& c : report.criticals) {
    if (c.find(L"LSASS") != std::wstring::npos) foundLsass = true;
  }
  assert(foundLsass);

  printf("OK\n");
}

inline void TestReportGeneratorText() {
  printf("  TestReportGeneratorText... ");

  ReportGenerator generator;
  SystemSnapshot snap;
  snap.id = 1;
  snap.host = L"TEST";

  std::vector<DiagnosticCheck> diagnostics;
  SystemReport report = generator.Generate(snap, diagnostics);
  std::wstring text = generator.ToText(report);

  assert(text.find(L"MONIX SYSTEM REPORT") != std::wstring::npos);
  assert(text.find(L"Overall Score") != std::wstring::npos);

  printf("OK\n");
}

inline void RunAllFase7Tests() {
  printf("FASE 7 Tests:\n");
  TestActionExecutorRegistry();
  TestActionExecutorExecute();
  TestActionExecutorRateLimit();
  TestActionExecutorHistory();
  TestActionExecutorUnknownType();
  TestExporterSnapshotJson();
  TestExporterSnapshotCsv();
  TestExporterSnapshotText();
  TestExporterSelectiveFields();
  TestExporterProcessHistory();
  TestExporterNetworkHistory();
  TestExporterHtml();
  TestReportGenerator();
  TestReportGeneratorHtml();
  TestReportGeneratorCriticals();
  TestReportGeneratorText();
  printf("  All FASE 7 tests passed.\n");
}

}
