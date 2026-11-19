#include <doctest/doctest.h>

#include "telemetry/PipelineOrchestrator.hpp"
#include "telemetry/state/TimelineRing.hpp"
#include "scram/RiskRule.hpp"
#include "logging/LogManager.hpp"
#include "ui/AppStateGroups.hpp"
#include "app/bootstrap/CliParser.hpp"

#include <memory>
#include <stdexcept>
#include <string>

namespace {
class DuplicateFindingRule final : public monix::RiskRule {
 public:
  const wchar_t* Name() const override { return L"duplicate"; }

  void Evaluate(const monix::Snapshot&,
                const monix::Snapshot*,
                std::vector<monix::ScramFinding>& findings) override {
    findings.push_back({L"duplicate finding", L"same insight", {}, 10});
  }
};
}

TEST_CASE("CLI consumes an option value without parsing it as another switch") {
  wchar_t executable[] = L"Monix";
  wchar_t reference[] = L"--reference";
  wchar_t consumedSwitch[] = L"--test";
  wchar_t* argv[] = {executable, reference, consumedSwitch};

  const auto args = monix::ParseCliArgs(3, argv);

  CHECK(args.referenceDir == L"--test");
  CHECK_FALSE(args.testMode);
}

TEST_CASE("CLI discovers core and extended core test modes independently") {
  wchar_t executable[] = L"Monix";
  wchar_t core[] = L"--test-core";
  wchar_t extended[] = L"--test-core-extended";
  wchar_t* coreArgv[] = {executable, core};
  wchar_t* extendedArgv[] = {executable, extended};

  const auto coreArgs = monix::ParseCliArgs(2, coreArgv);
  const auto extendedArgs = monix::ParseCliArgs(2, extendedArgv);

  CHECK(coreArgs.testCoreMode);
  CHECK_FALSE(coreArgs.testCoreExtendedMode);
  CHECK(extendedArgs.testCoreExtendedMode);
  CHECK_FALSE(extendedArgs.testCoreMode);
}

TEST_CASE("CLI accepts an empty command line without enabling test modes") {
  wchar_t executable[] = L"Monix";
  wchar_t* argv[] = {executable};

  const auto args = monix::ParseCliArgs(1, argv);

  CHECK_FALSE(args.testMode);
  CHECK_FALSE(args.testVulkanMode);
  CHECK_FALSE(args.testCoreMode);
  CHECK_FALSE(args.testCoreExtendedMode);
}

TEST_CASE("Pipeline validates original telemetry values before normalization") {
  monix::telemetry::PipelineOrchestrator pipeline;
  monix::ScramEngine scram;
  monix::ScramResult result;
  monix::Snapshot snapshot;
  snapshot.cpuPct = 150.0;
  snapshot.ramTotalBytes = 1;
  snapshot.ramUsedBytes = 2;

  const auto processed = pipeline.ProcessSnapshot(snapshot, nullptr, scram, result, 1, 1);

  CHECK(processed.validationIssues > 0);
  CHECK(snapshot.cpuPct == 100.0);
  CHECK(snapshot.ramUsedBytes == snapshot.ramTotalBytes);
  bool sawOriginalCpuValue = false;
  for (const auto& issue : pipeline.GetValidator().Issues()) {
    if (issue.field == std::string("cpuPct") &&
        issue.level == monix::telemetry::ValidationLevel::Invalid &&
        issue.value == 150.0) {
      sawOriginalCpuValue = true;
    }
  }
  CHECK(sawOriginalCpuValue);
}

TEST_CASE("TimelineRing safely supports zero capacity") {
  monix::telemetry::TimelineRing ring(0);
  monix::Snapshot snapshot;

  ring.Push(snapshot);

  CHECK(ring.Capacity() == 0);
  CHECK(ring.Count() == 0);
  CHECK(ring.At(0) == nullptr);
  CHECK_THROWS_AS(ring.Current(), std::out_of_range);
}

TEST_CASE("SCRAM debounce advances once per distinct finding per tick") {
  monix::ScramEngine engine;
  engine.AddRule(std::make_unique<DuplicateFindingRule>());
  engine.AddRule(std::make_unique<DuplicateFindingRule>());
  monix::Snapshot snapshot;

  for (int i = 0; i < 6; ++i) {
    engine.Evaluate(snapshot, nullptr);
  }
  CHECK(engine.Evaluate(snapshot, nullptr).riskScore == 0);
  CHECK(engine.Evaluate(snapshot, nullptr).riskScore == 10);
}

TEST_CASE("LogManager invokes sound callback and reports dedup updates") {
  monix::LogManager manager({});
  int soundCalls = 0;
  manager.SetOnSound([&soundCalls] { ++soundCalls; });
  monix::LogEntry affected;

  CHECK(manager.Push(L"test", L"WARNING", L"message", monix::ColorRole::Warning,
                     {}, {}, {}, monix::EventType::TelemetrySample, &affected));
  CHECK(affected.repeatCount == 1);
  CHECK(affected.severity == L"WARNING");
  CHECK_FALSE(manager.Push(L"test", L"WARNING", L"message", monix::ColorRole::Warning,
                           {}, {}, {}, monix::EventType::TelemetrySample, &affected));

  CHECK(soundCalls == 1);
  CHECK(affected.repeatCount == 2);
  CHECK(manager.Entries().back().repeatCount == 2);
}

TEST_CASE("LogManager preserves repeated real events and does not cap session entries") {
  monix::LogManagerConfig config;
  config.bufferSize = 0;
  config.deduplicate = false;
  monix::LogManager manager(config);

  for (int i = 0; i < 120; ++i) {
    CHECK(manager.Push(L"test", L"INFO", L"same real event", monix::ColorRole::White,
                       {}, {}, {}, monix::EventType::TelemetrySample));
  }
  CHECK(manager.EntriesSize() == 120);

  monix::LogEntry fatal;
  CHECK(manager.Push(L"test", L"FATAL", L"fatal severity is preserved",
                     monix::ColorRole::Fatal, {}, {}, {},
                     monix::EventType::Error, &fatal));
  CHECK(fatal.severity == L"FATAL");
  CHECK(fatal.level == monix::LogLevel::Critical);
  CHECK(manager.EntriesSize() == 121);
}

TEST_CASE("LogManager preserves all eight presentation severity labels") {
  monix::LogManagerConfig config;
  config.bufferSize = 0;
  config.deduplicate = false;
  monix::LogManager manager(config);
  const wchar_t* levels[] = {
    L"TRACE", L"DEBUG", L"INFO", L"NOTICE",
    L"WARNING", L"ERROR", L"CRITICAL", L"FATAL"
  };

  for (const wchar_t* level : levels) {
    monix::LogEntry entry;
    REQUIRE(manager.Push(L"severity-test", level, L"severity identity",
                         monix::ColorRole::White, {}, {}, {},
                         monix::EventType::TelemetrySample, &entry));
    CHECK(entry.severity == level);
  }
  CHECK(manager.EntriesSize() == 8);
}

TEST_CASE("Paused log view remains immutable while the live buffer rolls over") {
  monix::LogState state;
  for (std::uint64_t id = 1; id <= 3; ++id) {
    monix::LogEntry entry;
    entry.eventId = id;
    entry.message = L"event " + std::to_wstring(id);
    state.entries.push_back(std::move(entry));
  }

  state.SyncPause(true);
  REQUIRE(state.freezeActive);
  REQUIRE(state.pausedAtCount == 3u);
  CHECK(state.VisibleEntries().size() == 3u);

  state.entries.erase(state.entries.begin(), state.entries.begin() + 2);
  monix::LogEntry newest;
  newest.eventId = 4;
  newest.message = L"event 4";
  state.entries.push_back(std::move(newest));

  const auto& frozen = state.VisibleEntries();
  REQUIRE(frozen.size() == 3u);
  CHECK(frozen[0].eventId == 1u);
  CHECK(frozen[1].eventId == 2u);
  CHECK(frozen[2].eventId == 3u);
  CHECK(state.entries.front().eventId == 3u);
  CHECK(state.entries.back().eventId == 4u);

  state.ClearPausedView();
  CHECK(state.freezeActive);
  CHECK(state.VisibleEntries().empty());

  state.SyncPause(false);
  CHECK_FALSE(state.freezeActive);
  REQUIRE(state.VisibleEntries().size() == 2u);
  CHECK(state.VisibleEntries().front().eventId == 3u);
  CHECK(state.VisibleEntries().back().eventId == 4u);
}

TEST_CASE("LogManager clear removes records without recycling session identities") {
  monix::LogManagerConfig config;
  config.bufferSize = 0;
  config.deduplicate = false;
  monix::LogManager manager(config);
  monix::LogEntry first;
  monix::LogEntry second;

  REQUIRE(manager.Push(L"test", L"INFO", L"before clear", monix::ColorRole::White,
                       {}, {}, {}, monix::EventType::TelemetrySample, &first));
  manager.Clear();
  CHECK(manager.EntriesSize() == 0);
  CHECK(manager.Push(L"test", L"INFO", L"after clear", monix::ColorRole::White,
                     {}, {}, {}, monix::EventType::TelemetrySample, &second));
  CHECK(second.eventId > first.eventId);
  CHECK(second.sequenceId > first.sequenceId);
  CHECK(manager.EntriesSize() == 1);
}
