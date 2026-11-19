#include <cassert>
#include <chrono>
#include <cmath>
#include <future>
#include <functional>
#include <iostream>
#include <string>
#include <thread>
#include <vector>
#include <sstream>
#include <iomanip>
#include <unordered_map>
#include <algorithm>
#include <memory>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "FailureInjector.hpp"
#include "PlatformInterfaces.hpp"
#include "SecretDetector.hpp"
#include "UltraPipeline.hpp"
#include "../../../../src/core/collectors/activityview/ActivityView.hpp"
#include "../../../../src/core/collectors/correlation/EventCorrelation.hpp"
#include "../../../../src/core/collectors/filesystem/FilesystemDeduplicator.hpp"
#include "../../../../src/core/collectors/forensic/ForensicMode.hpp"
#include "../../../../src/core/collectors/integrity_storage/IntegrityStorage.hpp"
#include "../../../../src/core/collectors/inspector/EventInspector.hpp"
#include "../../../../src/core/collectors/livestream/LiveStream.hpp"
#include "../../../../src/core/collectors/retention/RetentionPolicy.hpp"
#include "../../../../src/core/collectors/ruleengine/RuleEngine.hpp"
#include "../../../../src/core/collectors/selfmonitor/SelfMonitor.hpp"
#include "../../../../src/core/collectors/storage/EventStorage.hpp"
#include "../../../../src/core/eventbus/EventBus.hpp"
#include "../../../../src/core/events/EventFactory.hpp"
#include "../../../../src/core/validation/QuarantineManager.hpp"
#include "../../../../src/core/validation/ValidationMetrics.hpp"

using namespace monix::collectors::failureinject;
using namespace monix::platform;
using namespace monix::security;
using namespace monix::integration;

struct TestResult { std::string name; bool passed; double elapsed_ms = 0; };
static std::vector<TestResult> results;

#define RUN_TEST(name) do { \
  std::cerr << "  " << #name << "... "; \
  auto _start = std::chrono::high_resolution_clock::now(); \
  bool ok = false; \
  try { ok = test_##name(); } catch (...) { ok = false; } \
  auto _end = std::chrono::high_resolution_clock::now(); \
  double _ms = std::chrono::duration<double, std::milli>(_end - _start).count(); \
  results.push_back({#name, ok, _ms}); \
  if (ok) std::cerr << "[PASS] (" << std::fixed << std::setprecision(1) << _ms << "ms)\n"; \
  else std::cerr << "[FAIL]\n"; \
} while(0)

#define ASSERT_TRUE(expr) do { if (!(expr)) { std::cerr << "\n    FAIL: " << #expr << " (line " << __LINE__ << ")"; return false; } } while(0)
#define ASSERT_FALSE(expr) ASSERT_TRUE(!(expr))
#define ASSERT_EQ(a, b) do { if ((a) != (b)) { std::cerr << "\n    FAIL: " << #a << " != " << #b << " (line " << __LINE__ << ")"; return false; } } while(0)

static ScanResult scanText(SecretDetector& det, const std::string& text) {
  return det.scanText(text);
}

// ===== Phase 45: Failure Injection Tests =====

static bool test_fi_collector_failure() {
  FailureInjector injector;
  auto result = injector.injectCollectorFailure("filesystem", FailureSeverity::Transient);
  ASSERT_TRUE(result.injected);
  ASSERT_TRUE(result.system_survived);
  ASSERT_EQ(result.error_events_generated, static_cast<std::size_t>(1));
  return true;
}

static bool test_fi_storage_failure() {
  FailureInjector injector;
  auto result = injector.injectStorageFailure("disk full");
  ASSERT_TRUE(result.injected);
  ASSERT_TRUE(result.system_survived);
  auto state = injector.getState();
  ASSERT_TRUE(state.total_failures >= static_cast<std::size_t>(1));
  return true;
}

static bool test_fi_permission_denied() {
  FailureInjector injector;
  auto result = injector.injectPermissionDenied("/etc/shadow");
  ASSERT_TRUE(result.injected);
  auto state = injector.getState();
  ASSERT_TRUE(state.total_error_events >= static_cast<std::size_t>(1));
  return true;
}

static bool test_fi_invalid_schema() {
  FailureInjector injector;
  auto result = injector.injectInvalidSchema("missing field 'event_type'");
  ASSERT_TRUE(result.injected);
  ASSERT_TRUE(result.system_survived);
  return true;
}

static bool test_fi_corrupted_event() {
  FailureInjector injector;
  auto result = injector.injectCorruptedEvent("E123");
  ASSERT_TRUE(result.injected);
  ASSERT_TRUE(result.system_survived);
  return true;
}

static bool test_fi_adapter_disconnect() {
  FailureInjector injector;
  auto result = injector.injectAdapterDisconnect("camera_adapter");
  ASSERT_TRUE(result.injected);
  ASSERT_TRUE(result.system_survived);
  return true;
}

static bool test_fi_notification_failure() {
  FailureInjector injector;
  auto result = injector.injectNotificationFailure();
  ASSERT_TRUE(result.injected);
  ASSERT_TRUE(result.system_survived);
  return true;
}

static bool test_fi_eventbus_congestion() {
  FailureInjector injector;
  auto result = injector.injectEventBusCongestion(5000);
  ASSERT_TRUE(result.injected);
  ASSERT_TRUE(result.system_survived);
  return true;
}

static bool test_fi_system_survives_multiple() {
  FailureInjector injector;
  for (int i = 0; i < 100; i++) {
    injector.injectCollectorFailure("fs_" + std::to_string(i), FailureSeverity::Transient);
  }
  auto state = injector.getState();
  ASSERT_TRUE(state.operational);
  ASSERT_TRUE(state.total_failures >= static_cast<std::size_t>(100));
  return true;
}

static bool test_fi_error_events_generated() {
  FailureInjector injector;
  std::size_t error_count = 0;
  injector.setErrorCallback([&](const FailureEvent&) { error_count++; });
  injector.injectCollectorFailure("test", FailureSeverity::Transient);
  injector.injectStorageFailure("test");
  injector.injectPermissionDenied("test");
  ASSERT_TRUE(error_count >= static_cast<std::size_t>(3));
  return true;
}

static bool test_fi_severity_levels() {
  FailureInjector injector;
  auto t = injector.injectCollectorFailure("c1", FailureSeverity::Transient);
  auto p = injector.injectCollectorFailure("c2", FailureSeverity::Persistent);
  auto f = injector.injectCollectorFailure("c3", FailureSeverity::Fatal);
  ASSERT_TRUE(t.system_survived);
  ASSERT_TRUE(p.system_survived);
  return true;
}

static bool test_fi_recovery_with_plan() {
  FailureInjector injector;
  RecoveryPlan plan;
  plan.for_type = FailureType::CollectorCrash;
  plan.action = "restart_collector";
  plan.max_retries = 3;
  injector.addRecoveryPlan(plan);
  auto result = injector.injectCollectorFailure("test", FailureSeverity::Transient);
  ASSERT_TRUE(result.recovery == RecoveryStatus::Recovered);
  return true;
}

static bool test_fi_recent_failures() {
  FailureInjector injector;
  for (int i = 0; i < 5; i++) {
    injector.injectCollectorFailure("c" + std::to_string(i), FailureSeverity::Transient);
  }
  auto recent = injector.recentFailures(3);
  ASSERT_EQ(recent.size(), static_cast<std::size_t>(3));
  return true;
}

// ===== Phase 46: Platform Abstraction Tests =====

static bool test_plat_current_platform() {
  auto p = PlatformFactory::currentPlatform();
  ASSERT_TRUE(p == PlatformType::Windows);
  return true;
}

static bool test_plat_capabilities() {
  auto caps = PlatformFactory::getCapabilities();
  ASSERT_TRUE(caps.supports_process_enumeration);
  ASSERT_TRUE(caps.supports_file_system_watching);
  ASSERT_TRUE(caps.supports_network_enumeration);
  ASSERT_TRUE(caps.supports_user_sessions);
  return true;
}

static bool test_plat_process_provider() {
  auto provider = PlatformFactory::createProcessProvider();
  ASSERT_TRUE(provider != nullptr);
  ASSERT_EQ(provider->platform(), PlatformType::Windows);
  auto procs = provider->enumerateProcesses();
  ASSERT_TRUE(procs.size() > 0);
  return true;
}

static bool test_plat_fs_provider() {
  auto provider = PlatformFactory::createFileSystemProvider();
  ASSERT_TRUE(provider != nullptr);
  ASSERT_TRUE(provider->fileExists("C:\\Windows\\System32\\kernel32.dll"));
  return true;
}

static bool test_plat_network_provider() {
  auto provider = PlatformFactory::createNetworkProvider();
  ASSERT_TRUE(provider != nullptr);
  auto ifaces = provider->enumerateInterfaces();
  ASSERT_TRUE(ifaces.size() > 0);
  return true;
}

static bool test_plat_session_provider() {
  auto provider = PlatformFactory::createUserSessionProvider();
  ASSERT_TRUE(provider != nullptr);
  auto sessions = provider->enumerateSessions();
  ASSERT_TRUE(sessions.size() > 0);
  return true;
}

static bool test_plat_fs_list_dir() {
  auto provider = PlatformFactory::createFileSystemProvider();
  auto entries = provider->listDirectory("C:\\Windows\\System32");
  ASSERT_TRUE(entries.size() > 0);
  return true;
}

static bool test_plat_process_running() {
  auto provider = PlatformFactory::createProcessProvider();
  auto procs = provider->enumerateProcesses();
  ASSERT_TRUE(procs.size() > 0);
  DWORD current_pid = GetCurrentProcessId();
  ASSERT_TRUE(provider->isProcessRunning(current_pid));
  ASSERT_FALSE(provider->isProcessRunning(99999999));
  return true;
}

// ===== Phase 47: Security/Privacy Tests =====

static bool test_sec_password_detection() {
  SecretDetector detector;
  auto result = scanText(detector, "password=secret123");
  ASSERT_TRUE(result.has_secrets);
  ASSERT_TRUE(result.secrets_found >= static_cast<std::size_t>(1));
  return true;
}

static bool test_sec_token_detection() {
  SecretDetector detector;
  auto result = scanText(detector, "bearer_token=abc123def456");
  ASSERT_TRUE(result.has_secrets);
  return true;
}

static bool test_sec_api_key_detection() {
  SecretDetector detector;
  auto result = scanText(detector, "api_key=sk_live_1234567890abcdef");
  ASSERT_TRUE(result.has_secrets);
  return true;
}

static bool test_sec_private_key_detection() {
  SecretDetector detector;
  auto result = scanText(detector, "-----BEGIN RSA PRIVATE KEY-----");
  ASSERT_TRUE(result.has_secrets);
  return true;
}

static bool test_sec_credit_card_detection() {
  SecretDetector detector;
  auto result = scanText(detector, "card=4111-1111-1111-1111");
  ASSERT_TRUE(result.has_secrets);
  return true;
}

static bool test_sec_ssn_detection() {
  SecretDetector detector;
  auto result = scanText(detector, "ssn=123-45-6789");
  ASSERT_TRUE(result.has_secrets);
  return true;
}

static bool test_sec_redact_full() {
  SecretDetector detector;
  auto redacted = detector.redact("secret_password", RedactionLevel::Full);
  ASSERT_EQ(redacted, std::string("***************"));
  return true;
}

static bool test_sec_redact_partial() {
  SecretDetector detector;
  auto redacted = detector.redact("secret_password", RedactionLevel::Partial);
  ASSERT_EQ(redacted, std::string("se***********rd"));
  return true;
}

static bool test_sec_no_secrets_in_clean_text() {
  SecretDetector detector;
  auto result = scanText(detector, "this is a normal log message about file access");
  ASSERT_FALSE(result.has_secrets);
  return true;
}

static bool test_sec_policy_redact_off() {
  SecretDetector detector;
  PrivacyPolicy policy;
  policy.redact_passwords = false;
  detector.setPolicy(policy);
  auto result = scanText(detector, "password=secret123");
  ASSERT_FALSE(result.has_secrets);
  return true;
}

static bool test_sec_scan_fields() {
  SecretDetector detector;
  std::unordered_map<std::string, std::string> fields = {
    {"user", "admin"},
    {"password", "password=s3cret"},
    {"action", "login"}
  };
  auto result = detector.scanFields(fields);
  ASSERT_TRUE(result.has_secrets);
  ASSERT_TRUE(result.secrets_found >= static_cast<std::size_t>(1));
  return true;
}

static bool test_sec_custom_pattern() {
  SecretDetector detector;
  SecretPattern pattern;
  pattern.type = SecretType::ApiKey;
  pattern.name = "custom_key";
  pattern.regex_pattern = "X-API-KEY-[0-9]+";
  pattern.default_redaction = RedactionLevel::Full;
  detector.addPattern(pattern);
  auto result = scanText(detector, "X-API-KEY-12345");
  ASSERT_TRUE(result.has_secrets);
  return true;
}

// ===== Phase 48: Final Integration Tests =====

static bool test_pipe_process_valid() {
  UltraPipeline pipeline;
  pipeline.setValidator([](const PipelineEvent& e) { return e.isValid(); });

  PipelineEvent event;
  event.event_id = "E1";
  event.event_type = "file.modified";
  event.source = "filesystem";

  auto result = pipeline.processEvent(event);
  ASSERT_TRUE(result.accepted);
  ASSERT_FALSE(result.quarantined);
  return true;
}

static bool test_pipe_quarantine_invalid() {
  UltraPipeline pipeline;
  pipeline.setValidator([](const PipelineEvent&) { return false; });

  PipelineEvent event;
  event.event_id = "E-invalid";
  event.event_type = "test";

  auto result = pipeline.processEvent(event);
  ASSERT_FALSE(result.accepted);
  ASSERT_TRUE(result.quarantined);
  ASSERT_EQ(result.failed_at, PipelineStage::Validation);
  ASSERT_EQ(pipeline.metrics().events_quarantined, static_cast<std::size_t>(1));
  return true;
}

static bool test_pipe_noise_filter() {
  UltraPipeline pipeline;
  pipeline.setValidator([](const PipelineEvent&) { return true; });
  pipeline.setFilter([](const PipelineEvent&) { return false; });

  PipelineEvent event;
  event.event_id = "E1";
  event.event_type = "test";

  auto result = pipeline.processEvent(event);
  ASSERT_TRUE(result.noisy_filtered);
  return true;
}

static bool test_pipe_storage() {
  UltraPipeline pipeline;
  pipeline.setValidator([](const PipelineEvent&) { return true; });
  std::size_t stored = 0;
  pipeline.setStore([&](const PipelineEvent&) { stored++; return true; });

  PipelineEvent event;
  event.event_id = "E1";
  event.event_type = "test";

  pipeline.processEvent(event);
  ASSERT_EQ(stored, static_cast<std::size_t>(1));
  return true;
}

static bool test_pipe_callback() {
  UltraPipeline pipeline;
  pipeline.setValidator([](const PipelineEvent&) { return true; });
  std::size_t callback_count = 0;
  pipeline.setEventCallback([&](const PipelineEvent&) { callback_count++; });

  PipelineEvent event;
  event.event_id = "E1";
  event.event_type = "test";

  pipeline.processEvent(event);
  ASSERT_EQ(callback_count, static_cast<std::size_t>(1));
  return true;
}

static bool test_pipe_metrics_during_validator() {
  UltraPipeline pipeline;
  std::promise<void> validatorEntered;
  std::promise<void> releaseValidator;
  const auto releaseSignal = releaseValidator.get_future().share();
  pipeline.setValidator([&](const PipelineEvent&) {
    validatorEntered.set_value();
    releaseSignal.wait();
    return true;
  });

  PipelineEvent event;
  event.event_id = "E1";
  event.event_type = "test";
  std::thread worker([&] { pipeline.processEvent(event); });

  const bool validatorStarted =
    validatorEntered.get_future().wait_for(std::chrono::seconds(2)) == std::future_status::ready;
  if (!validatorStarted) {
    releaseValidator.set_value();
    worker.join();
    return false;
  }

  auto metrics = std::async(std::launch::async, [&] { return pipeline.metrics(); });
  const bool metricsResponsive =
    metrics.wait_for(std::chrono::milliseconds(250)) == std::future_status::ready;
  releaseValidator.set_value();
  worker.join();
  const PipelineMetrics observed = metrics.get();
  const PipelineMetrics completed = pipeline.metrics();

  ASSERT_TRUE(metricsResponsive);
  ASSERT_EQ(observed.events_received, static_cast<std::size_t>(1));
  ASSERT_EQ(completed.events_valid, static_cast<std::size_t>(1));
  return true;
}

static bool test_pipe_pause_resume() {
  UltraPipeline pipeline;
  pipeline.setValidator([](const PipelineEvent&) { return true; });
  pipeline.pause();
  ASSERT_EQ(pipeline.state(), PipelineState::Paused);

  PipelineEvent event;
  event.event_id = "E1";
  event.event_type = "test";

  auto result = pipeline.processEvent(event);
  ASSERT_FALSE(result.accepted);

  pipeline.resume();
  ASSERT_EQ(pipeline.state(), PipelineState::Idle);
  return true;
}

static bool test_pipe_shutdown() {
  UltraPipeline pipeline;
  pipeline.setValidator([](const PipelineEvent&) { return true; });
  pipeline.shutdown();

  PipelineEvent event;
  event.event_id = "E1";
  event.event_type = "test";

  auto result = pipeline.processEvent(event);
  ASSERT_FALSE(result.accepted);
  return true;
}

static bool test_pipe_metrics() {
  UltraPipeline pipeline;
  pipeline.setValidator([](const PipelineEvent&) { return true; });

  for (int i = 0; i < 10; i++) {
    PipelineEvent event;
    event.event_id = "E" + std::to_string(i);
    event.event_type = "test";
    pipeline.processEvent(event);
  }

  auto m = pipeline.metrics();
  ASSERT_EQ(m.events_received, static_cast<std::size_t>(10));
  ASSERT_EQ(m.events_valid, static_cast<std::size_t>(10));
  return true;
}

static bool test_pipe_disable_stage() {
  UltraPipeline pipeline;
  pipeline.setValidator([](const PipelineEvent& e) { return e.isValid(); });
  pipeline.enableStage(PipelineStage::Storage, false);
  std::size_t stored = 0;
  pipeline.setStore([&](const PipelineEvent&) { stored++; return true; });

  PipelineEvent event;
  event.event_id = "E1";
  event.event_type = "test";

  auto result = pipeline.processEvent(event);
  ASSERT_TRUE(result.accepted);
  ASSERT_EQ(stored, static_cast<std::size_t>(0));
  return true;
}

static bool test_pipe_normalize_default() {
  UltraPipeline pipeline;
  pipeline.setValidator([](const PipelineEvent&) { return true; });

  PipelineEvent event;
  event.event_id = "E1";
  event.event_type = "test";
  event.timestamp_ms = 0;

  pipeline.processEvent(event);
  auto m = pipeline.metrics();
  ASSERT_TRUE(m.events_valid >= static_cast<std::size_t>(1));
  return true;
}

// ===== Phase 49: Final Test Matrix =====

static bool test_tm_event_core() {
  auto event = monix::events::EventFactory::createSimple(
    "monix", "test", {"test-source", "", "", monix::events::SourceKind::Unknown});
  ASSERT_TRUE(event.id.isValid());
  ASSERT_TRUE(event.type.isValid());
  ASSERT_EQ(event.qualifiedType(), std::string("monix.test"));
  return true;
}

static bool test_tm_event_bus() {
  monix::eventbus::EventBusConfig config;
  config.consumer_worker_count = 1;
  monix::eventbus::EventBus bus(config);
  bus.start();
  auto event = monix::events::EventFactory::createSimple(
    "monix", "bus_test", {"test-source", "", "", monix::events::SourceKind::Unknown});
  ASSERT_EQ(bus.publish(std::move(event)), monix::eventbus::IngestionResult::Accepted);
  auto health = bus.health();
  ASSERT_EQ(health.received, static_cast<std::uint64_t>(1));
  ASSERT_EQ(health.accepted, static_cast<std::uint64_t>(1));
  bus.stop();
  return true;
}

static bool test_tm_validation() {
  monix::validation::ValidationMetricsTracker tracker;
  tracker.recordValidated(monix::validation::ValidationStatus::Valid, 12.0);
  tracker.recordValidated(monix::validation::ValidationStatus::Invalid, 24.0);
  tracker.recordSource("filesystem", monix::validation::ValidationStatus::Valid);
  tracker.recordSource("filesystem", monix::validation::ValidationStatus::Invalid);
  auto health = tracker.health("filesystem");
  ASSERT_EQ(health.events_received, static_cast<std::uint64_t>(2));
  ASSERT_EQ(health.valid, static_cast<std::uint64_t>(1));
  ASSERT_EQ(health.invalid, static_cast<std::uint64_t>(1));
  ASSERT_TRUE(health.invalid_rate > 0.0);
  return true;
}

static bool test_tm_collectors_filesystem() {
  auto provider = PlatformFactory::createFileSystemProvider();
  ASSERT_TRUE(provider != nullptr);
  return true;
}

static bool test_tm_collectors_process() {
  auto provider = PlatformFactory::createProcessProvider();
  ASSERT_TRUE(provider != nullptr);
  return true;
}

static bool test_tm_collectors_network() {
  auto provider = PlatformFactory::createNetworkProvider();
  ASSERT_TRUE(provider != nullptr);
  return true;
}

static bool test_tm_collectors_user_session() {
  auto provider = PlatformFactory::createUserSessionProvider();
  ASSERT_TRUE(provider != nullptr);
  return true;
}

static bool test_tm_control_dedup() {
  monix::collectors::fs::FilesystemDeduplicator deduplicator(200);
  monix::collectors::fs::FilesystemEvent event;
  event.kind = monix::collectors::fs::FilesystemEventKind::FileModified;
  event.path = "C:\\monix-test\\item.txt";
  ASSERT_FALSE(deduplicator.isDuplicate(event, 1000));
  ASSERT_TRUE(deduplicator.isDuplicate(event, 1100));
  ASSERT_FALSE(deduplicator.isDuplicate(event, 1300));
  ASSERT_EQ(deduplicator.size(), static_cast<std::size_t>(1));
  return true;
}

static bool test_tm_control_rate_limit() {
  monix::collectors::forensic::ForensicConfig config;
  config.rate_limit_per_second = 5;
  monix::collectors::forensic::ForensicMode mode(config);
  ASSERT_TRUE(mode.withinRateLimit(5));
  ASSERT_FALSE(mode.withinRateLimit(6));
  return true;
}

static bool test_tm_control_quarantine() {
  monix::events::Event event = monix::events::EventFactory::createSimple(
    "filesystem", "modified", {"filesystem", "", "", monix::events::SourceKind::Unknown});
  monix::validation::ValidationResult validation;
  validation.status = monix::validation::ValidationStatus::Invalid;
  validation.addIssue(monix::validation::ValidationIssueCode::InvalidSource,
                      monix::validation::ValidationSeverity::Error,
                      "source", "source is invalid");
  monix::validation::QuarantineManager quarantine;
  quarantine.quarantine(event, validation, 1000);
  ASSERT_EQ(quarantine.size(), static_cast<std::size_t>(1));
  ASSERT_EQ(quarantine.totalQuarantined(), static_cast<std::uint64_t>(1));
  ASSERT_EQ(quarantine.aggregateCount(), static_cast<std::size_t>(1));
  auto entries = quarantine.drain();
  ASSERT_EQ(entries.size(), static_cast<std::size_t>(1));
  ASSERT_EQ(entries[0].status, monix::validation::ValidationStatus::Invalid);
  ASSERT_EQ(entries[0].issues[0].code, monix::validation::ValidationIssueCode::InvalidSource);
  ASSERT_EQ(quarantine.size(), static_cast<std::size_t>(0));
  return true;
}

static bool test_tm_control_correlation() {
  monix::collectors::correlation::CorrelationEngine engine;
  monix::collectors::correlation::CorrelatedEvent parent;
  parent.event_id = "E1";
  parent.correlation_id = "C1";
  parent.timestamp_ms = 100;
  engine.addEvent(parent);
  monix::collectors::correlation::CorrelatedEvent child;
  child.event_id = "E2";
  child.parent_event_id = "E1";
  child.correlation_id = "C1";
  child.timestamp_ms = 200;
  engine.addEvent(child);
  auto chain = engine.buildChain("C1");
  ASSERT_TRUE(chain.isValid());
  ASSERT_EQ(chain.size(), static_cast<std::size_t>(2));
  ASSERT_EQ(chain.started_ms, static_cast<std::int64_t>(100));
  ASSERT_EQ(chain.ended_ms, static_cast<std::int64_t>(200));
  ASSERT_EQ(engine.getChildren("E1").size(), static_cast<std::size_t>(1));
  return true;
}

static bool test_tm_storage_insert() {
  UltraPipeline pipeline;
  pipeline.setValidator([](const PipelineEvent&) { return true; });
  std::size_t count = 0;
  pipeline.setStore([&](const PipelineEvent&) { count++; return true; });
  PipelineEvent e; e.event_id = "E1"; e.event_type = "test";
  pipeline.processEvent(e);
  ASSERT_EQ(count, static_cast<std::size_t>(1));
  return true;
}

static bool test_tm_storage_retention() {
  using namespace monix::collectors::eventstore;
  EventStorage storage;
  StoredEvent old_debug;
  old_debug.event_id = "old-debug";
  old_debug.event_type = "diagnostic";
  old_debug.timestamp_ms = 1;
  old_debug.severity = EventSeverity::Debug;
  storage.insert(old_debug);
  StoredEvent current_critical;
  current_critical.event_id = "current-critical";
  current_critical.event_type = "security";
  current_critical.timestamp_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
    std::chrono::system_clock::now().time_since_epoch()).count();
  current_critical.severity = EventSeverity::Critical;
  storage.insert(current_critical);
  monix::collectors::retention::RetentionPolicy policy;
  monix::collectors::retention::RetentionConfig config;
  config.global_max_age_ms = 7 * 24 * 3600000;
  policy.setConfig(config);
  monix::collectors::retention::RetentionRule rule;
  rule.name = "expire-old-debug";
  rule.max_age_ms = 1000;
  rule.min_severity = EventSeverity::Debug;
  rule.max_severity = EventSeverity::Debug;
  policy.addRule(rule);
  auto result = policy.enforce(storage);
  ASSERT_EQ(result.events_removed, static_cast<std::size_t>(1));
  ASSERT_EQ(storage.count(), static_cast<std::size_t>(1));
  ASSERT_TRUE(storage.getById("old-debug").event_id.empty());
  ASSERT_EQ(storage.getById("current-critical").event_id, std::string("current-critical"));
  return true;
}

static bool test_tm_storage_rotation() {
  monix::collectors::eventstore::StorageConfig config;
  config.max_events = 4;
  config.rotation_size = 2;
  monix::collectors::eventstore::EventStorage storage(config);
  for (int i = 0; i < 3; ++i) {
    monix::collectors::eventstore::StoredEvent event;
    event.event_id = "E" + std::to_string(i);
    event.event_type = "test";
    storage.insert(event);
  }
  ASSERT_TRUE(storage.rotate());
  ASSERT_EQ(storage.count(), static_cast<std::size_t>(2));
  ASSERT_EQ(storage.metrics().total_rotations, static_cast<std::size_t>(1));
  ASSERT_TRUE(storage.getById("E0").event_id.empty());
  ASSERT_EQ(storage.getById("E2").event_id, std::string("E2"));
  return true;
}

static bool test_tm_storage_integrity() {
  monix::collectors::integritystore::IntegrityStorage storage;
  storage.storeRecord({"E1", "expected-hash", "", 0,
                       monix::collectors::integritystore::IntegrityStatus::Unchecked});
  ASSERT_FALSE(storage.verifyEvent("E1", "tampered-hash"));
  ASSERT_EQ(storage.getStatus("E1"),
            monix::collectors::integritystore::IntegrityStatus::Corrupted);
  auto corrupted = storage.corruptedRecords();
  ASSERT_EQ(corrupted.size(), static_cast<std::size_t>(1));
  ASSERT_EQ(corrupted[0].event_id, std::string("E1"));
  return true;
}

static bool test_tm_ui_live_stream() {
  monix::collectors::livestream::LiveStream stream;
  std::size_t delivered = 0;
  stream.setCallback([&](const monix::collectors::livestream::StreamEvent&) { ++delivered; });
  monix::collectors::livestream::StreamEvent event;
  event.event_id = "E1";
  event.event_type = "filesystem";
  event.summary = "file changed";
  stream.pushEvent(event);
  ASSERT_EQ(delivered, static_cast<std::size_t>(1));
  ASSERT_EQ(stream.totalEvents(), static_cast<std::size_t>(1));
  ASSERT_EQ(stream.visibleEvents()[0].event_id, std::string("E1"));
  return true;
}

static bool test_tm_ui_filtering() {
  UltraPipeline pipeline;
  pipeline.setValidator([](const PipelineEvent&) { return true; });
  pipeline.setFilter([](const PipelineEvent&) { return false; });
  PipelineEvent e; e.event_id = "E1"; e.event_type = "test";
  auto result = pipeline.processEvent(e);
  ASSERT_TRUE(result.noisy_filtered);
  return true;
}

static bool test_tm_ui_inspector() {
  monix::collectors::inspector::EventInspector inspector;
  monix::collectors::inspector::EventDetail event;
  event.event_id = "E2";
  event.event_type = "process.started";
  event.parent_event_id = "E1";
  event.session_id = "S1";
  inspector.inspect(event);
  ASSERT_TRUE(inspector.hasEvent());
  ASSERT_EQ(inspector.currentEvent().event_id, std::string("E2"));
  auto parents = inspector.parentLinks();
  ASSERT_EQ(parents.size(), static_cast<std::size_t>(1));
  ASSERT_EQ(parents[0].event_id, std::string("E1"));
  ASSERT_EQ(inspector.sessionLinks().size(), static_cast<std::size_t>(1));
  return true;
}

static bool test_tm_failure_injection() {
  FailureInjector injector;
  auto result = injector.injectCollectorFailure("test", FailureSeverity::Transient);
  ASSERT_TRUE(result.injected);
  ASSERT_TRUE(result.system_survived);
  return true;
}

static bool test_tm_platform_abstraction() {
  auto p = PlatformFactory::currentPlatform();
  ASSERT_TRUE(p != PlatformType::Unknown);
  return true;
}

static bool test_tm_security_redaction() {
  SecretDetector detector;
  const std::string password = std::string("pass") + "word=" + "sec" + "ret";
  auto scan = detector.scanText(password);
  ASSERT_TRUE(scan.has_secrets);
  ASSERT_EQ(scan.secrets_found, static_cast<std::size_t>(1));
  auto redacted = detector.redactField("message", password);
  ASSERT_EQ(redacted, std::string(password.size(), '*'));
  ASSERT_TRUE(redacted.find(std::string("sec") + "ret") == std::string::npos);
  return true;
}

static bool test_tm_pipeline_integration() {
  UltraPipeline pipeline;
  pipeline.setValidator([](const PipelineEvent& e) { return e.isValid(); });
  std::size_t stored = 0;
  pipeline.setStore([&](const PipelineEvent&) { stored++; return true; });
  PipelineEvent e; e.event_id = "E1"; e.event_type = "test";
  auto result = pipeline.processEvent(e);
  ASSERT_TRUE(result.accepted);
  ASSERT_EQ(stored, static_cast<std::size_t>(1));
  return true;
}

// ===== Acceptance Criteria Tests =====

static bool test_ac_event_core_stable() {
  auto event = monix::events::EventFactory::createSimple(
    "monix", "stable", {"acceptance-source", "", "", monix::events::SourceKind::Unknown});
  ASSERT_TRUE(event.id.isValid());
  ASSERT_TRUE(event.type.isValid());
  ASSERT_EQ(event.qualifiedType(), std::string("monix.stable"));
  return true;
}

static bool test_ac_event_bus_stable() {
  monix::eventbus::EventBusConfig config;
  config.consumer_worker_count = 1;
  monix::eventbus::EventBus bus(config);
  bus.start();
  auto event = monix::events::EventFactory::createSimple(
    "monix", "acceptance", {"acceptance-source", "", "", monix::events::SourceKind::Unknown});
  ASSERT_EQ(bus.publish(std::move(event)), monix::eventbus::IngestionResult::Accepted);
  ASSERT_EQ(bus.health().accepted, static_cast<std::uint64_t>(1));
  bus.stop();
  return true;
}

static bool test_ac_validation_stable() {
  monix::validation::ValidationMetricsTracker tracker;
  tracker.recordValidated(monix::validation::ValidationStatus::Valid, 8.0);
  tracker.recordValidated(monix::validation::ValidationStatus::Invalid, 16.0);
  auto metrics = tracker.snapshot();
  ASSERT_EQ(metrics.events_validated, static_cast<std::uint64_t>(2));
  ASSERT_EQ(metrics.events_valid, static_cast<std::uint64_t>(1));
  ASSERT_EQ(metrics.events_invalid, static_cast<std::uint64_t>(1));
  return true;
}

static bool test_ac_integrity_stable() {
  monix::collectors::integritystore::IntegrityStorage storage;
  storage.storeRecord({"E-valid", "hash-1", "", 0,
                       monix::collectors::integritystore::IntegrityStatus::Unchecked});
  ASSERT_TRUE(storage.verifyEvent("E-valid", "hash-1"));
  ASSERT_EQ(storage.getStatus("E-valid"),
            monix::collectors::integritystore::IntegrityStatus::Verified);
  return true;
}

static bool test_ac_quarantine_stable() {
  monix::events::Event event = monix::events::EventFactory::createSimple(
    "filesystem", "created", {"filesystem", "", "", monix::events::SourceKind::Unknown});
  monix::validation::ValidationResult validation;
  validation.status = monix::validation::ValidationStatus::Invalid;
  validation.addIssue(monix::validation::ValidationIssueCode::MissingSource,
                      monix::validation::ValidationSeverity::Fatal,
                      "source", "source is missing");
  monix::validation::QuarantineManager quarantine;
  quarantine.quarantine(event, validation, 42);
  auto entries = quarantine.drain();
  ASSERT_EQ(entries.size(), static_cast<std::size_t>(1));
  ASSERT_EQ(entries[0].event_id, event.id.toString());
  ASSERT_EQ(entries[0].status, monix::validation::ValidationStatus::Invalid);
  ASSERT_EQ(entries[0].issues[0].severity, monix::validation::ValidationSeverity::Fatal);
  ASSERT_EQ(quarantine.totalQuarantined(), static_cast<std::uint64_t>(1));
  return true;
}

static bool test_ac_collector_framework() {
  auto proc = PlatformFactory::createProcessProvider();
  auto fs = PlatformFactory::createFileSystemProvider();
  ASSERT_TRUE(proc != nullptr);
  ASSERT_TRUE(fs != nullptr);
  return true;
}

static bool test_ac_collector_lifecycle() {
  FailureInjector injector;
  auto result = injector.injectCollectorFailure("test", FailureSeverity::Transient);
  ASSERT_TRUE(result.system_survived);
  return true;
}

static bool test_ac_collector_health() {
  monix::collectors::selfmonitor::SelfMonitor monitor;
  monitor.setCollectorStatus("filesystem", monix::collectors::selfmonitor::HealthStatus::Unhealthy);
  monitor.setCollectorStatus("process", monix::collectors::selfmonitor::HealthStatus::Healthy);
  auto metrics = monitor.snapshot();
  ASSERT_EQ(metrics.collector_unhealthy, static_cast<std::size_t>(1));
  ASSERT_EQ(metrics.collector_healthy, static_cast<std::size_t>(1));
  ASSERT_TRUE(monitor.health().overall != monix::collectors::selfmonitor::HealthStatus::Healthy);
  return true;
}

static bool test_ac_filesystem_observation() {
  auto fs = PlatformFactory::createFileSystemProvider();
  auto entries = fs->listDirectory("C:\\Windows\\System32");
  ASSERT_TRUE(entries.size() > 0);
  return true;
}

static bool test_ac_process_observation() {
  auto proc = PlatformFactory::createProcessProvider();
  auto procs = proc->enumerateProcesses();
  ASSERT_TRUE(procs.size() > 0);
  return true;
}

static bool test_ac_external_adapters() {
  FailureInjector injector;
  auto result = injector.injectAdapterDisconnect("test_adapter");
  ASSERT_TRUE(result.injected);
  return true;
}

static bool test_ac_event_storage() {
  UltraPipeline pipeline;
  pipeline.setValidator([](const PipelineEvent&) { return true; });
  std::size_t count = 0;
  pipeline.setStore([&](const PipelineEvent&) { count++; return true; });
  for (int i = 0; i < 10; i++) {
    PipelineEvent e; e.event_id = "E" + std::to_string(i); e.event_type = "test";
    pipeline.processEvent(e);
  }
  ASSERT_EQ(count, static_cast<std::size_t>(10));
  return true;
}

static bool test_ac_live_stream() {
  monix::collectors::livestream::LiveStream stream;
  monix::collectors::livestream::StreamEvent event;
  event.event_id = "E-live";
  event.event_type = "process";
  stream.pushEvent(event);
  ASSERT_EQ(stream.totalEvents(), static_cast<std::size_t>(1));
  ASSERT_EQ(stream.visibleCount(), static_cast<std::size_t>(1));
  stream.pause();
  ASSERT_TRUE(stream.isPaused());
  return true;
}

static bool test_ac_event_inspector() {
  monix::collectors::inspector::EventInspector inspector;
  monix::collectors::inspector::EventDetail event;
  event.event_id = "E-parent";
  inspector.setChildren("E-parent", {"E-child-1", "E-child-2"});
  inspector.inspect(event);
  auto children = inspector.childLinks();
  ASSERT_EQ(children.size(), static_cast<std::size_t>(2));
  ASSERT_EQ(children[0].event_id, std::string("E-child-1"));
  ASSERT_EQ(children[1].event_id, std::string("E-child-2"));
  return true;
}

static bool test_ac_activity_view() {
  monix::collectors::activityview::ActivityView view;
  monix::collectors::activityview::ActivityEvent event;
  event.event_id = "E-login";
  event.timestamp_ms = 1000;
  event.event_type = "login";
  event.summary = "user login";
  view.addEvent("A-login", event);
  ASSERT_TRUE(view.hasActivity("A-login"));
  auto activity = view.getActivity("A-login");
  ASSERT_EQ(activity.eventCount(), static_cast<std::size_t>(1));
  ASSERT_TRUE(view.renderTimeline("A-login").find("login") != std::string::npos);
  return true;
}

static bool test_ac_rule_engine() {
  monix::collectors::ruleengine::RuleEngine engine;
  monix::collectors::ruleengine::Rule rule;
  rule.rule_id = "R1";
  rule.name = "Process start";
  rule.conditions.push_back({"event_type", monix::collectors::ruleengine::RuleOperator::Equals,
                             "process.started", {}});
  monix::collectors::ruleengine::RuleEffect effect;
  effect.action = monix::collectors::ruleengine::RuleAction::GenerateAnalysis;
  effect.analysis_type = "process_start_observed";
  rule.effects.push_back(effect);
  engine.addRule(rule);
  monix::collectors::ruleengine::ObservedEvent event;
  event.event_id = "E-process";
  event.event_type = "process.started";
  auto result = engine.evaluate(event, 1000);
  ASSERT_EQ(result.rules_matched, static_cast<std::size_t>(1));
  ASSERT_EQ(result.rules_evaluated, static_cast<std::size_t>(1));
  ASSERT_EQ(result.generated.size(), static_cast<std::size_t>(1));
  ASSERT_EQ(result.generated[0].analysis_type, std::string("process_start_observed"));
  return true;
}

static bool test_ac_self_monitoring() {
  monix::collectors::selfmonitor::SelfMonitor monitor;
  monitor.recordMetric("pipeline.latency_ms", 4.0, monix::collectors::selfmonitor::MetricType::Histogram);
  monitor.recordMetric("pipeline.latency_ms", 6.0, monix::collectors::selfmonitor::MetricType::Histogram);
  monitor.incrementCounter("events.accepted", 3);
  auto latency = monitor.getMetric("pipeline.latency_ms");
  ASSERT_EQ(latency.count, static_cast<std::size_t>(2));
  ASSERT_TRUE(latency.avg == 5.0);
  ASSERT_EQ(monitor.getMetric("events.accepted").sum, 3.0);
  ASSERT_EQ(monitor.totalRecordings(), static_cast<std::size_t>(3));
  return true;
}

static bool test_ac_performance_benchmarks() {
  constexpr int event_count = 10000;
  UltraPipeline pipeline;
  pipeline.setValidator([](const PipelineEvent& event) { return event.isValid(); });
  pipeline.setFilter([](const PipelineEvent&) { return true; });
  std::size_t stored = 0;
  std::size_t callbacks = 0;
  pipeline.setStore([&](const PipelineEvent&) { ++stored; return true; });
  pipeline.setEventCallback([&](const PipelineEvent&) { ++callbacks; });
  auto start = std::chrono::high_resolution_clock::now();
  std::size_t accepted = 0;
  for (int i = 0; i < event_count; i++) {
    PipelineEvent event;
    event.event_id = "E" + std::to_string(i);
    event.event_type = "test";
    event.metadata["correlation"] = "C1";
    if (pipeline.processEvent(event).accepted) ++accepted;
  }
  auto end = std::chrono::high_resolution_clock::now();
  double ms = std::chrono::duration<double, std::milli>(end - start).count();
  ASSERT_EQ(accepted, static_cast<std::size_t>(event_count));
  ASSERT_EQ(stored, static_cast<std::size_t>(event_count));
  ASSERT_EQ(callbacks, static_cast<std::size_t>(event_count));
  ASSERT_EQ(pipeline.metrics().events_correlated, static_cast<std::size_t>(event_count));
  ASSERT_TRUE(ms < 5000.0);
  return true;
}

static bool test_ac_stress_100k() {
  UltraPipeline pipeline;
  pipeline.setValidator([](const PipelineEvent&) { return true; });
  std::size_t count = 0;
  pipeline.setStore([&](const PipelineEvent&) { count++; return true; });
  for (int i = 0; i < 100000; i++) {
    PipelineEvent e; e.event_id = "E" + std::to_string(i); e.event_type = "test";
    pipeline.processEvent(e);
  }
  ASSERT_EQ(count, static_cast<std::size_t>(100000));
  return true;
}

static bool test_ac_failure_injection() {
  FailureInjector injector;
  for (int i = 0; i < 50; i++) {
    injector.injectCollectorFailure("c" + std::to_string(i), FailureSeverity::Transient);
  }
  auto state = injector.getState();
  ASSERT_TRUE(state.operational);
  return true;
}

static bool test_ac_platform_abstraction() {
  auto caps = PlatformFactory::getCapabilities();
  ASSERT_TRUE(caps.supports_process_enumeration);
  ASSERT_TRUE(caps.supports_file_system_watching);
  return true;
}

static bool test_ac_security_review() {
  SecretDetector detector;
  const std::string credential = std::string("pass") + "word=" + "sec" + "ret";
  auto sensitive = detector.scanText(credential);
  auto clean = detector.scanText("normal log message");
  ASSERT_TRUE(sensitive.has_secrets);
  ASSERT_FALSE(clean.has_secrets);
  ASSERT_EQ(detector.redactField("log", credential), std::string(credential.size(), '*'));
  return true;
}

static bool test_ac_privacy_review() {
  SecretDetector detector;
  PrivacyPolicy policy;
  policy.redact_passwords = true;
  policy.redact_tokens = true;
  policy.redact_api_keys = true;
  detector.setPolicy(policy);
  const std::string key = std::string("api_") + "key=" + "test" + "_value_123";
  auto result = detector.scanText(key);
  ASSERT_TRUE(result.has_secrets);
  ASSERT_EQ(detector.redactField("config", key), std::string(key.size(), '*'));
  return true;
}

static bool test_ac_full_integration() {
  UltraPipeline pipeline;
  pipeline.setValidator([](const PipelineEvent& e) { return e.isValid(); });
  pipeline.setFilter([](const PipelineEvent&) { return true; });
  std::size_t stored = 0;
  pipeline.setStore([&](const PipelineEvent&) { stored++; return true; });
  std::size_t callbacks = 0;
  pipeline.setEventCallback([&](const PipelineEvent&) { callbacks++; });

  for (int i = 0; i < 1000; i++) {
    PipelineEvent e;
    e.event_id = "E" + std::to_string(i);
    e.event_type = "file.modified";
    e.source = "filesystem";
    e.severity = "Info";
    pipeline.processEvent(e);
  }

  ASSERT_EQ(stored, static_cast<std::size_t>(1000));
  ASSERT_EQ(callbacks, static_cast<std::size_t>(1000));
  return true;
}

#ifndef MONIX_KERNEL_BUILD
int main() {
  std::cerr << "=== MONIX Phases 45-49 Tests ===\n\n";

  std::cerr << "--- Phase 45: Failure Injection ---\n";
  RUN_TEST(fi_collector_failure);
  RUN_TEST(fi_storage_failure);
  RUN_TEST(fi_permission_denied);
  RUN_TEST(fi_invalid_schema);
  RUN_TEST(fi_corrupted_event);
  RUN_TEST(fi_adapter_disconnect);
  RUN_TEST(fi_notification_failure);
  RUN_TEST(fi_eventbus_congestion);
  RUN_TEST(fi_system_survives_multiple);
  RUN_TEST(fi_error_events_generated);
  RUN_TEST(fi_severity_levels);
  RUN_TEST(fi_recovery_with_plan);
  RUN_TEST(fi_recent_failures);

  std::cerr << "\n--- Phase 46: Platform Abstraction ---\n";
  RUN_TEST(plat_current_platform);
  RUN_TEST(plat_capabilities);
  RUN_TEST(plat_process_provider);
  RUN_TEST(plat_fs_provider);
  RUN_TEST(plat_network_provider);
  RUN_TEST(plat_session_provider);
  RUN_TEST(plat_fs_list_dir);
  RUN_TEST(plat_process_running);

  std::cerr << "\n--- Phase 47: Security/Privacy ---\n";
  RUN_TEST(sec_password_detection);
  RUN_TEST(sec_token_detection);
  RUN_TEST(sec_api_key_detection);
  RUN_TEST(sec_private_key_detection);
  RUN_TEST(sec_credit_card_detection);
  RUN_TEST(sec_ssn_detection);
  RUN_TEST(sec_redact_full);
  RUN_TEST(sec_redact_partial);
  RUN_TEST(sec_no_secrets_in_clean_text);
  RUN_TEST(sec_policy_redact_off);
  RUN_TEST(sec_scan_fields);
  RUN_TEST(sec_custom_pattern);

  std::cerr << "\n--- Phase 48: Final Integration ---\n";
  RUN_TEST(pipe_process_valid);
  RUN_TEST(pipe_quarantine_invalid);
  RUN_TEST(pipe_noise_filter);
  RUN_TEST(pipe_storage);
  RUN_TEST(pipe_callback);
  RUN_TEST(pipe_metrics_during_validator);
  RUN_TEST(pipe_pause_resume);
  RUN_TEST(pipe_shutdown);
  RUN_TEST(pipe_metrics);
  RUN_TEST(pipe_disable_stage);
  RUN_TEST(pipe_normalize_default);

  std::cerr << "\n--- Phase 49: Final Test Matrix ---\n";
  RUN_TEST(tm_event_core);
  RUN_TEST(tm_event_bus);
  RUN_TEST(tm_validation);
  RUN_TEST(tm_collectors_filesystem);
  RUN_TEST(tm_collectors_process);
  RUN_TEST(tm_collectors_network);
  RUN_TEST(tm_collectors_user_session);
  RUN_TEST(tm_control_dedup);
  RUN_TEST(tm_control_rate_limit);
  RUN_TEST(tm_control_quarantine);
  RUN_TEST(tm_control_correlation);
  RUN_TEST(tm_storage_insert);
  RUN_TEST(tm_storage_retention);
  RUN_TEST(tm_storage_rotation);
  RUN_TEST(tm_storage_integrity);
  RUN_TEST(tm_ui_live_stream);
  RUN_TEST(tm_ui_filtering);
  RUN_TEST(tm_ui_inspector);
  RUN_TEST(tm_failure_injection);
  RUN_TEST(tm_platform_abstraction);
  RUN_TEST(tm_security_redaction);
  RUN_TEST(tm_pipeline_integration);

  std::cerr << "\n--- Acceptance Criteria ---\n";
  RUN_TEST(ac_event_core_stable);
  RUN_TEST(ac_event_bus_stable);
  RUN_TEST(ac_validation_stable);
  RUN_TEST(ac_integrity_stable);
  RUN_TEST(ac_quarantine_stable);
  RUN_TEST(ac_collector_framework);
  RUN_TEST(ac_collector_lifecycle);
  RUN_TEST(ac_collector_health);
  RUN_TEST(ac_filesystem_observation);
  RUN_TEST(ac_process_observation);
  RUN_TEST(ac_external_adapters);
  RUN_TEST(ac_event_storage);
  RUN_TEST(ac_live_stream);
  RUN_TEST(ac_event_inspector);
  RUN_TEST(ac_activity_view);
  RUN_TEST(ac_rule_engine);
  RUN_TEST(ac_self_monitoring);
  RUN_TEST(ac_performance_benchmarks);
  RUN_TEST(ac_stress_100k);
  RUN_TEST(ac_failure_injection);
  RUN_TEST(ac_platform_abstraction);
  RUN_TEST(ac_security_review);
  RUN_TEST(ac_privacy_review);
  RUN_TEST(ac_full_integration);

  int passed = 0, failed = 0;
  double total_ms = 0;
  for (const auto& r : results) {
    if (r.passed) passed++; else failed++;
    total_ms += r.elapsed_ms;
  }
  std::cerr << "\n=== Results: " << passed << " passed, " << failed << " failed (total " << std::fixed << std::setprecision(1) << total_ms << "ms) ===\n";
  return failed > 0 ? 1 : 0;
}
#endif

#ifdef MONIX_KERNEL_BUILD

struct KBoolTestEntry {
  const char* display_name;
  bool (*func)();
};

static const KBoolTestEntry s_kbooltests[] = {
  {"FI collector failure", test_fi_collector_failure},
  {"FI storage failure", test_fi_storage_failure},
  {"FI permission denied", test_fi_permission_denied},
  {"FI invalid schema", test_fi_invalid_schema},
  {"FI corrupted event", test_fi_corrupted_event},
  {"FI adapter disconnect", test_fi_adapter_disconnect},
  {"FI notification failure", test_fi_notification_failure},
  {"FI eventbus congestion", test_fi_eventbus_congestion},
  {"FI system survives multiple", test_fi_system_survives_multiple},
  {"FI error events generated", test_fi_error_events_generated},
  {"FI severity levels", test_fi_severity_levels},
  {"FI recovery with plan", test_fi_recovery_with_plan},
  {"FI recent failures", test_fi_recent_failures},
  {"Platform current platform", test_plat_current_platform},
  {"Platform capabilities", test_plat_capabilities},
  {"Platform process provider", test_plat_process_provider},
  {"Platform filesystem provider", test_plat_fs_provider},
  {"Platform network provider", test_plat_network_provider},
  {"Platform session provider", test_plat_session_provider},
  {"Platform filesystem list dir", test_plat_fs_list_dir},
  {"Platform process running", test_plat_process_running},
  {"Security password detection", test_sec_password_detection},
  {"Security token detection", test_sec_token_detection},
  {"Security API key detection", test_sec_api_key_detection},
  {"Security private key detection", test_sec_private_key_detection},
  {"Security credit card detection", test_sec_credit_card_detection},
  {"Security SSN detection", test_sec_ssn_detection},
  {"Security redact full", test_sec_redact_full},
  {"Security redact partial", test_sec_redact_partial},
  {"Security no secrets in clean text", test_sec_no_secrets_in_clean_text},
  {"Security policy redact off", test_sec_policy_redact_off},
  {"Security scan fields", test_sec_scan_fields},
  {"Security custom pattern", test_sec_custom_pattern},
  {"Pipeline process valid", test_pipe_process_valid},
  {"Pipeline quarantine invalid", test_pipe_quarantine_invalid},
  {"Pipeline noise filter", test_pipe_noise_filter},
  {"Pipeline storage", test_pipe_storage},
  {"Pipeline callback", test_pipe_callback},
  {"Pipeline metrics during validator", test_pipe_metrics_during_validator},
  {"Pipeline pause resume", test_pipe_pause_resume},
  {"Pipeline shutdown", test_pipe_shutdown},
  {"Pipeline metrics", test_pipe_metrics},
  {"Pipeline disable stage", test_pipe_disable_stage},
  {"Pipeline normalize default", test_pipe_normalize_default},
  {"Traceability event core", test_tm_event_core},
  {"Traceability event bus", test_tm_event_bus},
  {"Traceability validation", test_tm_validation},
  {"Traceability collectors filesystem", test_tm_collectors_filesystem},
  {"Traceability collectors process", test_tm_collectors_process},
  {"Traceability collectors network", test_tm_collectors_network},
  {"Traceability collectors user session", test_tm_collectors_user_session},
  {"Traceability control dedup", test_tm_control_dedup},
  {"Traceability control rate limit", test_tm_control_rate_limit},
  {"Traceability control quarantine", test_tm_control_quarantine},
  {"Traceability control correlation", test_tm_control_correlation},
  {"Traceability storage insert", test_tm_storage_insert},
  {"Traceability storage retention", test_tm_storage_retention},
  {"Traceability storage rotation", test_tm_storage_rotation},
  {"Traceability storage integrity", test_tm_storage_integrity},
  {"Traceability UI live stream", test_tm_ui_live_stream},
  {"Traceability UI filtering", test_tm_ui_filtering},
  {"Traceability UI inspector", test_tm_ui_inspector},
  {"Traceability failure injection", test_tm_failure_injection},
  {"Traceability platform abstraction", test_tm_platform_abstraction},
  {"Traceability security redaction", test_tm_security_redaction},
  {"Traceability pipeline integration", test_tm_pipeline_integration},
  {"Acceptance event core stable", test_ac_event_core_stable},
  {"Acceptance event bus stable", test_ac_event_bus_stable},
  {"Acceptance validation stable", test_ac_validation_stable},
  {"Acceptance integrity stable", test_ac_integrity_stable},
  {"Acceptance quarantine stable", test_ac_quarantine_stable},
  {"Acceptance collector framework", test_ac_collector_framework},
  {"Acceptance collector lifecycle", test_ac_collector_lifecycle},
  {"Acceptance collector health", test_ac_collector_health},
  {"Acceptance filesystem observation", test_ac_filesystem_observation},
  {"Acceptance process observation", test_ac_process_observation},
  {"Acceptance external adapters", test_ac_external_adapters},
  {"Acceptance event storage", test_ac_event_storage},
  {"Acceptance live stream", test_ac_live_stream},
  {"Acceptance event inspector", test_ac_event_inspector},
  {"Acceptance activity view", test_ac_activity_view},
  {"Acceptance rule engine", test_ac_rule_engine},
  {"Acceptance self monitoring", test_ac_self_monitoring},
  {"Acceptance performance benchmarks", test_ac_performance_benchmarks},
  {"Acceptance stress 100k", test_ac_stress_100k},
  {"Acceptance failure injection", test_ac_failure_injection},
  {"Acceptance platform abstraction", test_ac_platform_abstraction},
  {"Acceptance security review", test_ac_security_review},
  {"Acceptance privacy review", test_ac_privacy_review},
  {"Acceptance full integration", test_ac_full_integration},
};

const KBoolTestEntry* GetKBoolTests_Phases45_49() { return s_kbooltests; }
std::size_t GetKBoolTestCount_Phases45_49() { return sizeof(s_kbooltests) / sizeof(s_kbooltests[0]); }
#endif
