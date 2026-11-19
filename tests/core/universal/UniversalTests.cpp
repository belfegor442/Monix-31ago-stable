#include "universal/Universal.hpp"
#include "events/EventFactory.hpp"
#include "events/EventSeverity.hpp"

#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

using namespace monix::events;
using namespace monix::universal;

static int gPassed = 0;
static int gFailed = 0;

#define TEST(name) printf("  %-55s ", name);
#define PASS() do { printf("[PASS]\n"); gPassed++; } while(0)
#define FAIL(msg) do { printf("[FAIL] %s\n", msg); gFailed++; } while(0)
#define ASSERT_TRUE(e) do { if (!(e)) { FAIL(#e); return; } } while(0)
#define ASSERT_FALSE(e) do { if ((e)) { FAIL(#e); return; } } while(0)
#define ASSERT_EQ(a, b) do { if ((a) != (b)) { FAIL(#a " != " #b); return; } } while(0)
#define ASSERT_NE(a, b) do { if ((a) == (b)) { FAIL(#a " == " #b); return; } } while(0)
#define ASSERT_GE(a, b) do { if ((a) < (b)) { FAIL(#a " < " #b); return; } } while(0)

static SourceRef testSource() {
  return {"test.src", "Test", "1.0", SourceKind::Synthetic};
}

static Event rawObs(std::uint64_t seq, std::int64_t occ, const char* entity = "cpu0") {
  auto ev = EventFactory::createSimple("monix", "load", testSource(), EventSeverity::Info);
  ev.sequence = seq;
  ev.time.occurrence = occ;
  ev.time.ingestion = occ + 10;
  ev.entity = EntityRef{entity, EntityKind::Unknown, std::nullopt};
  return ev;
}

static Event semantic(const char* act, std::uint64_t seq, std::int64_t occ,
                      const char* entity = "cpu0", const char* name = "CPU_LOAD_HIGH") {
  auto ev = EventFactory::createSimple("monix", name, testSource(), EventSeverity::Warning);
  ev.sequence = seq;
  ev.time.occurrence = occ;
  ev.time.ingestion = occ + 5;
  ev.entity = EntityRef{entity, EntityKind::Unknown, std::nullopt};
  ev.action = Action{act, std::nullopt};
  ev.flags = ev.flags | EventFlags::Derived;
  ev.provenance.kind = ProvenanceKind::Derived;
  return ev;
}

static std::string repStr(const Representation& r) {
  std::string s = r.condition_id + "|" + r.subject + "|" + r.situation + "|" +
                  TransitionKindName(r.transition) + "|" +
                  std::to_string(r.transition_time_ms) + "|" +
                  std::to_string(r.observed_time_ms) + "|" +
                  std::to_string(r.duration_ms) + "|" +
                  std::to_string(r.evidence.first_sequence) + "|" +
                  std::to_string(r.evidence.last_sequence) + "|" +
                  std::to_string(r.evidence.observation_count) + "|" +
                  std::to_string(r.evidence.semantic_event_count) + "|";
  for (std::uint64_t n : r.evidence.notable_sequences) s += std::to_string(n) + ";";
  return s;
}

// ==================== Contract Tests ====================

static void test_submit_result_names() {
  TEST("SubmitResult: all names");
  ASSERT_EQ(std::string(SubmitResultName(SubmitResult::Accepted)), "Accepted");
  ASSERT_EQ(std::string(SubmitResultName(SubmitResult::Invalid)), "Invalid");
  ASSERT_EQ(std::string(SubmitResultName(SubmitResult::Suppressed)), "Suppressed");
  ASSERT_EQ(std::string(SubmitResultName(SubmitResult::Ignored)), "Ignored");
  PASS();
}

static void test_transition_kind_names() {
  TEST("TransitionKind: all names");
  ASSERT_EQ(std::string(TransitionKindName(TransitionKind::Opened)), "Opened");
  ASSERT_EQ(std::string(TransitionKindName(TransitionKind::Closed)), "Closed");
  PASS();
}

static void test_condition_key() {
  TEST("makeConditionKey: type + entity");
  EventType t{"monix", "CPU_LOAD_HIGH", 0};
  EntityRef e{"cpu0", EntityKind::Unknown, std::nullopt};
  ASSERT_EQ(Universal::makeConditionKey(t, e), std::string("monix.CPU_LOAD_HIGH/cpu0"));
  PASS();
}

// ==================== observe() Tests ====================

static void test_observe_valid() {
  TEST("observe: valid accepted, aggregate + history");
  Universal u;
  ASSERT_EQ(u.observe(rawObs(1, 100)), SubmitResult::Accepted);
  ASSERT_EQ(u.observe(rawObs(2, 200)), SubmitResult::Accepted);
  ASSERT_EQ(u.historySize(), std::size_t(2));
  auto agg = u.observationAggregate("cpu0");
  ASSERT_TRUE(agg.has_value());
  ASSERT_EQ(agg->count, std::uint64_t(2));
  ASSERT_EQ(agg->first_sequence, std::uint64_t(1));
  ASSERT_EQ(agg->last_sequence, std::uint64_t(2));
  ASSERT_EQ(agg->first_time_ms, std::int64_t(100));
  ASSERT_EQ(agg->last_time_ms, std::int64_t(200));
  ASSERT_EQ(u.activeConditionCount(), std::size_t(0));
  PASS();
}

static void test_observe_rejects_missing_entity() {
  TEST("observe: rejects missing entity");
  Universal u;
  auto ev = rawObs(1, 100);
  ev.entity.reset();
  ASSERT_EQ(u.observe(ev), SubmitResult::Invalid);
  ASSERT_EQ(u.historySize(), std::size_t(0));
  PASS();
}

static void test_observe_rejects_derived_event() {
  TEST("observe: rejects derived event");
  Universal u;
  auto ev = rawObs(1, 100);
  ev.flags = ev.flags | EventFlags::Derived;
  ASSERT_EQ(u.observe(ev), SubmitResult::Invalid);
  ASSERT_EQ(u.historySize(), std::size_t(0));
  PASS();
}

static void test_observe_rejects_non_finite_values() {
  TEST("observe: rejects non-finite numeric values");
  Universal u;
  auto ev = rawObs(1, 100);
  ev.payload.set("value", std::numeric_limits<double>::quiet_NaN());
  ASSERT_EQ(u.observe(ev), SubmitResult::Invalid);
  ASSERT_EQ(u.historySize(), std::size_t(0));
  PASS();
}

static void test_observe_rejects_bad_time() {
  TEST("observe: rejects invalid event_time/observed_time");
  Universal u;
  auto ev = rawObs(1, 100);
  ev.time.occurrence = 0;
  ASSERT_EQ(u.observe(ev), SubmitResult::Invalid);
  auto ev2 = rawObs(2, 100);
  ev2.time.ingestion = 0;
  ASSERT_EQ(u.observe(ev2), SubmitResult::Invalid);
  ASSERT_EQ(u.historySize(), std::size_t(0));
  PASS();
}

// ==================== emitEvent() Validation Tests ====================

static void test_emit_rejects_not_derived() {
  TEST("emitEvent: rejects raw (non-derived) event");
  Universal u;
  auto ev = semantic("opened", 1, 100);
  ev.flags = EventFlags::None;
  ASSERT_EQ(u.emitEvent(ev), SubmitResult::Invalid);
  ASSERT_EQ(u.activeConditionCount(), std::size_t(0));
  PASS();
}

static void test_emit_rejects_missing_action() {
  TEST("emitEvent: rejects missing action");
  Universal u;
  auto ev = semantic("opened", 1, 100);
  ev.action.reset();
  ASSERT_EQ(u.emitEvent(ev), SubmitResult::Invalid);
  ASSERT_EQ(u.activeConditionCount(), std::size_t(0));
  PASS();
}

static void test_emit_rejects_bad_action_name() {
  TEST("emitEvent: rejects unknown action name");
  Universal u;
  ASSERT_EQ(u.emitEvent(semantic("resumed", 1, 100)), SubmitResult::Invalid);
  ASSERT_EQ(u.activeConditionCount(), std::size_t(0));
  PASS();
}

static void test_emit_rejects_missing_entity() {
  TEST("emitEvent: rejects missing entity");
  Universal u;
  auto ev = semantic("opened", 1, 100);
  ev.entity.reset();
  ASSERT_EQ(u.emitEvent(ev), SubmitResult::Invalid);
  ASSERT_EQ(u.activeConditionCount(), std::size_t(0));
  PASS();
}

// ==================== Canonical Scenario Tests ====================

static void test_observations_alone_never_open() {
  TEST("Reposo: observaciones sin evento no abren condicion");
  Universal u;
  std::vector<Representation> reps;
  u.onRepresentation([&](const Representation& r) { reps.push_back(r); });
  for (std::uint64_t i = 1; i <= 100; ++i) {
    ASSERT_EQ(u.observe(rawObs(i, 1000 + static_cast<std::int64_t>(i) * 10)), SubmitResult::Accepted);
  }
  ASSERT_EQ(reps.size(), std::size_t(0));
  ASSERT_EQ(u.activeConditionCount(), std::size_t(0));
  PASS();
}

static void test_open_close_cycle() {
  TEST("Ciclo: abierto/cerrado produce 2 representaciones");
  Universal u;
  std::vector<Representation> reps;
  u.onRepresentation([&](const Representation& r) { reps.push_back(r); });

  ASSERT_EQ(u.observe(rawObs(1, 100)), SubmitResult::Accepted);
  auto openEv = semantic("opened", 2, 200);
  openEv.payload.set("value", 91.5);
  ASSERT_EQ(u.emitEvent(openEv), SubmitResult::Accepted);

  ASSERT_EQ(reps.size(), std::size_t(1));
  ASSERT_EQ(reps[0].transition, TransitionKind::Opened);
  ASSERT_EQ(reps[0].subject, std::string("cpu0"));
  ASSERT_EQ(reps[0].situation, std::string("monix.CPU_LOAD_HIGH"));
  ASSERT_EQ(reps[0].condition_id, std::string("cond-1"));
  ASSERT_EQ(reps[0].transition_time_ms, std::int64_t(200));
  ASSERT_EQ(reps[0].observed_time_ms, std::int64_t(205));
  ASSERT_EQ(reps[0].duration_ms, std::int64_t(0));
  ASSERT_TRUE(reps[0].has_value);
  ASSERT_TRUE(std::abs(reps[0].value - 91.5) < 1e-9);
  ASSERT_EQ(reps[0].evidence.first_sequence, std::uint64_t(1));
  ASSERT_EQ(reps[0].evidence.observation_count, std::uint64_t(1));
  ASSERT_EQ(u.activeConditionCount(), std::size_t(1));

  auto key = Universal::makeConditionKey(EventType{"monix", "CPU_LOAD_HIGH", 0},
                                         EntityRef{"cpu0", EntityKind::Unknown, std::nullopt});
  auto active = u.activeCondition(key);
  ASSERT_TRUE(active.has_value());
  ASSERT_EQ(active->semantic_event_count, std::uint64_t(1));

  ASSERT_EQ(u.observe(rawObs(3, 250)), SubmitResult::Accepted);
  ASSERT_EQ(u.emitEvent(semantic("cleared", 4, 500)), SubmitResult::Accepted);

  ASSERT_EQ(reps.size(), std::size_t(2));
  ASSERT_EQ(reps[1].transition, TransitionKind::Closed);
  ASSERT_EQ(reps[1].condition_id, std::string("cond-1"));
  ASSERT_EQ(reps[1].transition_time_ms, std::int64_t(500));
  ASSERT_EQ(reps[1].duration_ms, std::int64_t(300));
  ASSERT_EQ(reps[1].evidence.observation_count, std::uint64_t(2));
  ASSERT_EQ(reps[1].evidence.semantic_event_count, std::uint64_t(2));
  ASSERT_EQ(u.activeConditionCount(), std::size_t(0));
  ASSERT_FALSE(u.activeCondition(key).has_value());
  PASS();
}

static void test_duplicate_open_suppressed() {
  TEST("Supresion: apertura repetida no genera spam");
  Universal u;
  std::vector<Representation> reps;
  u.onRepresentation([&](const Representation& r) { reps.push_back(r); });

  ASSERT_EQ(u.emitEvent(semantic("opened", 1, 100)), SubmitResult::Accepted);
  ASSERT_EQ(u.emitEvent(semantic("opened", 2, 200)), SubmitResult::Suppressed);
  ASSERT_EQ(u.emitEvent(semantic("opened", 3, 300)), SubmitResult::Suppressed);
  ASSERT_EQ(reps.size(), std::size_t(1));
  ASSERT_EQ(reps[0].transition, TransitionKind::Opened);
  ASSERT_EQ(u.activeConditionCount(), std::size_t(1));

  auto key = Universal::makeConditionKey(EventType{"monix", "CPU_LOAD_HIGH", 0},
                                         EntityRef{"cpu0", EntityKind::Unknown, std::nullopt});
  auto active = u.activeCondition(key);
  ASSERT_TRUE(active.has_value());
  ASSERT_EQ(active->semantic_event_count, std::uint64_t(3));
  PASS();
}

static void test_close_without_open_ignored() {
  TEST("Invariante: cierre sin apertura ignorado");
  Universal u;
  std::vector<Representation> reps;
  u.onRepresentation([&](const Representation& r) { reps.push_back(r); });
  ASSERT_EQ(u.emitEvent(semantic("cleared", 1, 100)), SubmitResult::Ignored);
  ASSERT_EQ(reps.size(), std::size_t(0));
  ASSERT_EQ(u.activeConditionCount(), std::size_t(0));
  PASS();
}

// ==================== Evidence Tests ====================

static void test_evidence_precursor_included() {
  TEST("Evidencia: observacion previa (precursor) incluida");
  Universal u;
  ASSERT_EQ(u.observe(rawObs(7, 50)), SubmitResult::Accepted);
  ASSERT_EQ(u.emitEvent(semantic("opened", 9, 500)), SubmitResult::Accepted);
  auto key = Universal::makeConditionKey(EventType{"monix", "CPU_LOAD_HIGH", 0},
                                         EntityRef{"cpu0", EntityKind::Unknown, std::nullopt});
  auto active = u.activeCondition(key);
  ASSERT_TRUE(active.has_value());
  ASSERT_EQ(active->evidence.first_sequence, std::uint64_t(7));
  ASSERT_EQ(active->evidence.observation_count, std::uint64_t(1));
  PASS();
}

static void test_evidence_fallback_when_no_observations() {
  TEST("Evidencia: secuencia de apertura si no hay observaciones");
  Universal u;
  ASSERT_EQ(u.emitEvent(semantic("opened", 5, 100)), SubmitResult::Accepted);
  auto key = Universal::makeConditionKey(EventType{"monix", "CPU_LOAD_HIGH", 0},
                                         EntityRef{"cpu0", EntityKind::Unknown, std::nullopt});
  auto active = u.activeCondition(key);
  ASSERT_TRUE(active.has_value());
  ASSERT_EQ(active->evidence.first_sequence, std::uint64_t(5));
  ASSERT_EQ(active->evidence.observation_count, std::uint64_t(0));
  PASS();
}

static void test_evidence_notable_capped() {
  TEST("Evidencia: secuencias destacadas limitadas a 8");
  Universal u;
  std::vector<Representation> reps;
  u.onRepresentation([&](const Representation& r) { reps.push_back(r); });
  ASSERT_EQ(u.emitEvent(semantic("opened", 1, 100)), SubmitResult::Accepted);
  for (std::uint64_t i = 2; i <= 11; ++i) {
    ASSERT_EQ(u.emitEvent(semantic("opened", i, 100 + static_cast<std::int64_t>(i) * 10)), SubmitResult::Suppressed);
  }
  ASSERT_EQ(u.emitEvent(semantic("cleared", 12, 1000)), SubmitResult::Accepted);
  ASSERT_EQ(reps.size(), std::size_t(2));
  ASSERT_EQ(reps[1].evidence.notable_sequences.size(), Evidence::kMaxNotableSequences);
  ASSERT_EQ(reps[1].evidence.semantic_event_count, std::uint64_t(12));
  ASSERT_EQ(reps[1].evidence.notable_sequences.front(), std::uint64_t(1));
  PASS();
}

// ==================== History Tests ====================

static void test_history_cap_aggregate_survives() {
  TEST("Historial: cap 4096, agregado sobrevive");
  Universal u;
  const std::uint64_t total = 5000;
  for (std::uint64_t i = 1; i <= total; ++i) {
    ASSERT_EQ(u.observe(rawObs(i, 100 + static_cast<std::int64_t>(i))), SubmitResult::Accepted);
  }
  ASSERT_EQ(u.historySize(), Universal::kMaxHistory);
  auto agg = u.observationAggregate("cpu0");
  ASSERT_TRUE(agg.has_value());
  ASSERT_EQ(agg->count, total);
  ASSERT_EQ(agg->first_sequence, std::uint64_t(1));
  ASSERT_EQ(agg->last_sequence, total);
  PASS();
}

// ==================== Phase 2: State Engine Tests ====================

static void test_cpu_threshold_flow() {
  TEST("CPU_THRESHOLD: umbral abre/cierra y actualiza estado");
  Universal u;
  std::vector<Representation> reps;
  u.onRepresentation([&](const Representation& r) { reps.push_back(r); });

  const int values[] = {85, 86, 87, 88, 89, 90, 91, 92, 93, 92, 91, 90, 89};
  std::uint64_t seq = 0;
  std::int64_t t = 1000;
  bool active = false;
  for (int v : values) {
    auto obs = rawObs(++seq, t);
    obs.payload.set("value", static_cast<double>(v));
    ASSERT_EQ(u.observe(obs), SubmitResult::Accepted);

    if (!active && v > 90) {
      auto ev = semantic("opened", ++seq, t, "cpu", "CPU_HIGH_START");
      ev.payload.set("condition", std::string("CPU_LOAD"));
      ev.payload.set("value", static_cast<double>(v));
      ev.payload.set("state_var", std::string("load"));
      ev.payload.set("state", std::string("HIGH"));
      ASSERT_EQ(u.emitEvent(ev), SubmitResult::Accepted);
      active = true;
      ASSERT_EQ(u.activeConditionKeys("cpu").size(), std::size_t(1));
    } else if (active && v < 90) {
      auto ev = semantic("cleared", ++seq, t, "cpu", "CPU_HIGH_END");
      ev.payload.set("condition", std::string("CPU_LOAD"));
      ev.payload.set("value", static_cast<double>(v));
      ev.payload.set("state_var", std::string("load"));
      ev.payload.set("state", std::string("NORMAL"));
      ASSERT_EQ(u.emitEvent(ev), SubmitResult::Accepted);
      active = false;
    }
    t += 1000;
  }

  ASSERT_EQ(reps.size(), std::size_t(2));
  ASSERT_EQ(reps[0].transition, TransitionKind::Opened);
  ASSERT_EQ(reps[0].situation, std::string("CPU_LOAD"));
  ASSERT_EQ(reps[0].transition_time_ms, std::int64_t(7000));
  ASSERT_EQ(reps[1].transition, TransitionKind::Closed);
  ASSERT_EQ(reps[1].situation, std::string("CPU_LOAD"));
  ASSERT_EQ(reps[1].transition_time_ms, std::int64_t(13000));
  ASSERT_EQ(reps[1].duration_ms, std::int64_t(6000));

  auto es = u.entityState("cpu");
  ASSERT_TRUE(es.has_value());
  ASSERT_EQ(es->variables.at("load").current, std::string("NORMAL"));
  ASSERT_EQ(es->variables.at("load").previous, std::string("HIGH"));
  ASSERT_EQ(es->variables.at("load").since_ms, std::int64_t(13000));
  ASSERT_EQ(es->active_conditions.size(), std::size_t(0));
  ASSERT_EQ(u.stateHistorySize(), std::size_t(2));
  ASSERT_EQ(u.activeConditionCount(), std::size_t(0));
  PASS();
}

static void test_state_changed_without_condition() {
  TEST("Estado: state_changed no genera condicion ni representacion");
  Universal u;
  int rep_count = 0;
  u.onRepresentation([&](const Representation&) { rep_count++; });

  auto e1 = semantic("state_changed", 1, 100, "net");
  e1.payload.set("state_var", std::string("link"));
  e1.payload.set("state", std::string("DEGRADED"));
  ASSERT_EQ(u.emitEvent(e1), SubmitResult::Accepted);

  auto e2 = semantic("state_changed", 2, 200, "net");
  e2.payload.set("state_var", std::string("link"));
  e2.payload.set("state", std::string("DEGRADED"));
  ASSERT_EQ(u.emitEvent(e2), SubmitResult::Accepted);

  auto e3 = semantic("state_changed", 3, 300, "net");
  e3.payload.set("state_var", std::string("link"));
  e3.payload.set("state", std::string("CONNECTED"));
  ASSERT_EQ(u.emitEvent(e3), SubmitResult::Accepted);

  ASSERT_EQ(rep_count, 0);
  ASSERT_EQ(u.activeConditionCount(), std::size_t(0));
  ASSERT_EQ(u.stateHistorySize(), std::size_t(2));
  auto es = u.entityState("net");
  ASSERT_TRUE(es.has_value());
  ASSERT_EQ(es->variables.at("link").current, std::string("CONNECTED"));
  ASSERT_EQ(es->variables.at("link").previous, std::string("DEGRADED"));
  ASSERT_EQ(es->variables.at("link").since_ms, std::int64_t(300));
  PASS();
}

static void test_state_payload_validation() {
  TEST("Contrato: payload state/condition invalido rechazado");
  Universal u;
  auto only_var = semantic("state_changed", 1, 100, "cpu");
  only_var.payload.set("state_var", std::string("load"));
  ASSERT_EQ(u.emitEvent(only_var), SubmitResult::Invalid);

  auto only_state = semantic("state_changed", 2, 100, "cpu");
  only_state.payload.set("state", std::string("HIGH"));
  ASSERT_EQ(u.emitEvent(only_state), SubmitResult::Invalid);

  auto missing = semantic("state_changed", 3, 100, "cpu");
  ASSERT_EQ(u.emitEvent(missing), SubmitResult::Invalid);

  auto empty_values = semantic("opened", 4, 100, "cpu");
  empty_values.payload.set("state_var", std::string(""));
  empty_values.payload.set("state", std::string("HIGH"));
  ASSERT_EQ(u.emitEvent(empty_values), SubmitResult::Invalid);

  auto partial_on_open = semantic("opened", 5, 100, "cpu");
  partial_on_open.payload.set("state_var", std::string("load"));
  ASSERT_EQ(u.emitEvent(partial_on_open), SubmitResult::Invalid);

  auto empty_condition = semantic("opened", 6, 100, "cpu");
  empty_condition.payload.set("condition", std::string(""));
  ASSERT_EQ(u.emitEvent(empty_condition), SubmitResult::Invalid);

  ASSERT_EQ(u.stateHistorySize(), std::size_t(0));
  ASSERT_EQ(u.activeConditionCount(), std::size_t(0));
  PASS();
}

static void test_emit_rejects_non_finite_values() {
  TEST("emitEvent: rejects non-finite representation values");
  Universal u;
  auto ev = semantic("opened", 1, 100);
  ev.payload.set("value", std::numeric_limits<double>::infinity());
  ASSERT_EQ(u.emitEvent(ev), SubmitResult::Invalid);
  ASSERT_EQ(u.activeConditionCount(), std::size_t(0));
  PASS();
}

static void test_state_updates_while_suppressed() {
  TEST("Estado: apertura repetida actualiza estado");
  Universal u;
  std::vector<Representation> reps;
  u.onRepresentation([&](const Representation& r) { reps.push_back(r); });

  auto o1 = semantic("opened", 1, 100, "cpu", "CPU_HIGH_START");
  o1.payload.set("condition", std::string("CPU_LOAD"));
  o1.payload.set("state_var", std::string("load"));
  o1.payload.set("state", std::string("HIGH"));
  ASSERT_EQ(u.emitEvent(o1), SubmitResult::Accepted);

  auto o2 = semantic("opened", 2, 200, "cpu", "CPU_HIGH_START");
  o2.payload.set("condition", std::string("CPU_LOAD"));
  o2.payload.set("state_var", std::string("load"));
  o2.payload.set("state", std::string("EXTREME"));
  ASSERT_EQ(u.emitEvent(o2), SubmitResult::Suppressed);

  ASSERT_EQ(reps.size(), std::size_t(1));
  ASSERT_EQ(u.activeConditionKeys("cpu").size(), std::size_t(1));
  ASSERT_EQ(u.stateHistorySize(), std::size_t(2));
  auto es = u.entityState("cpu");
  ASSERT_TRUE(es.has_value());
  ASSERT_EQ(es->variables.at("load").current, std::string("EXTREME"));
  ASSERT_EQ(es->variables.at("load").previous, std::string("HIGH"));
  PASS();
}

static void test_simultaneous_conditions() {
  TEST("Condiciones simultaneas: cpu y disco (caso 6)");
  Universal u;
  std::vector<Representation> reps;
  u.onRepresentation([&](const Representation& r) { reps.push_back(r); });

  auto cpu_open = semantic("opened", 1, 100, "cpu", "CPU_HIGH_START");
  cpu_open.payload.set("condition", std::string("CPU_LOAD_HIGH"));
  ASSERT_EQ(u.emitEvent(cpu_open), SubmitResult::Accepted);

  auto disk_open = semantic("opened", 2, 150, "disk", "DISK_SLOW");
  disk_open.payload.set("condition", std::string("DISK_IO_HIGH"));
  ASSERT_EQ(u.emitEvent(disk_open), SubmitResult::Accepted);

  ASSERT_EQ(reps.size(), std::size_t(2));
  ASSERT_EQ(u.activeConditionCount(), std::size_t(2));
  auto cpu_keys = u.activeConditionKeys("cpu");
  auto disk_keys = u.activeConditionKeys("disk");
  ASSERT_EQ(cpu_keys.size(), std::size_t(1));
  ASSERT_EQ(cpu_keys[0], std::string("CPU_LOAD_HIGH/cpu"));
  ASSERT_EQ(disk_keys.size(), std::size_t(1));
  ASSERT_EQ(disk_keys[0], std::string("DISK_IO_HIGH/disk"));

  auto cpu_close = semantic("cleared", 3, 500, "cpu", "CPU_NORMAL");
  cpu_close.payload.set("condition", std::string("CPU_LOAD_HIGH"));
  ASSERT_EQ(u.emitEvent(cpu_close), SubmitResult::Accepted);
  ASSERT_EQ(u.activeConditionCount(), std::size_t(1));
  ASSERT_EQ(u.activeConditionKeys("disk").size(), std::size_t(1));

  auto disk_close = semantic("cleared", 4, 600, "disk", "DISK_OK");
  disk_close.payload.set("condition", std::string("DISK_IO_HIGH"));
  ASSERT_EQ(u.emitEvent(disk_close), SubmitResult::Accepted);
  ASSERT_EQ(u.activeConditionCount(), std::size_t(0));
  ASSERT_EQ(reps.size(), std::size_t(4));
  ASSERT_EQ(reps[2].transition, TransitionKind::Closed);
  ASSERT_EQ(reps[2].duration_ms, std::int64_t(400));
  PASS();
}

static void test_entity_isolation_pid_reuse() {
  TEST("Reuso de PID: estados aislados por instancia (caso 9)");
  Universal u;
  auto a1 = semantic("state_changed", 1, 100, "proc:50@10:00");
  a1.payload.set("state_var", std::string("status"));
  a1.payload.set("state", std::string("RUNNING"));
  ASSERT_EQ(u.emitEvent(a1), SubmitResult::Accepted);

  auto a2 = semantic("state_changed", 2, 200, "proc:50@10:00");
  a2.payload.set("state_var", std::string("status"));
  a2.payload.set("state", std::string("EXITED"));
  ASSERT_EQ(u.emitEvent(a2), SubmitResult::Accepted);

  auto b1 = semantic("state_changed", 3, 300, "proc:50@10:05");
  b1.payload.set("state_var", std::string("status"));
  b1.payload.set("state", std::string("RUNNING"));
  ASSERT_EQ(u.emitEvent(b1), SubmitResult::Accepted);

  auto es_a = u.entityState("proc:50@10:00");
  auto es_b = u.entityState("proc:50@10:05");
  ASSERT_TRUE(es_a.has_value());
  ASSERT_TRUE(es_b.has_value());
  ASSERT_EQ(es_a->variables.at("status").current, std::string("EXITED"));
  ASSERT_EQ(es_a->variables.at("status").previous, std::string("RUNNING"));
  ASSERT_EQ(es_b->variables.at("status").current, std::string("RUNNING"));
  ASSERT_EQ(es_b->variables.at("status").previous, std::string(""));
  ASSERT_EQ(u.stateHistorySize(), std::size_t(3));
  PASS();
}

static void test_state_history_cap() {
  TEST("Historial de estados: cap 4096");
  Universal u;
  for (std::uint64_t i = 1; i <= 5000; ++i) {
    auto ev = semantic("state_changed", i, 100 + static_cast<std::int64_t>(i), "sensor");
    ev.payload.set("state_var", std::string("v"));
    ev.payload.set("state", (i % 2) ? std::string("A") : std::string("B"));
    ASSERT_EQ(u.emitEvent(ev), SubmitResult::Accepted);
  }
  ASSERT_EQ(u.stateHistorySize(), Universal::kMaxStateHistory);
  PASS();
}

static void test_close_type_mismatch_needs_condition_payload() {
  TEST("Tipos distintos: cierre necesita payload condition");
  Universal u;
  std::vector<Representation> reps;
  u.onRepresentation([&](const Representation& r) { reps.push_back(r); });

  auto open_ev = semantic("opened", 1, 100, "net", "NETWORK_DEGRADED");
  ASSERT_EQ(u.emitEvent(open_ev), SubmitResult::Accepted);
  ASSERT_EQ(u.activeConditionCount(), std::size_t(1));

  auto close_ev = semantic("cleared", 2, 400, "net", "NETWORK_CONNECTED");
  ASSERT_EQ(u.emitEvent(close_ev), SubmitResult::Ignored);
  ASSERT_EQ(u.activeConditionCount(), std::size_t(1));
  ASSERT_EQ(reps.size(), std::size_t(1));

  auto close_fixed = semantic("cleared", 3, 500, "net", "NETWORK_CONNECTED");
  close_fixed.payload.set("condition", std::string("monix.NETWORK_DEGRADED"));
  ASSERT_EQ(u.emitEvent(close_fixed), SubmitResult::Accepted);
  ASSERT_EQ(u.activeConditionCount(), std::size_t(0));
  ASSERT_EQ(reps.size(), std::size_t(2));
  ASSERT_EQ(reps[1].situation, std::string("monix.NETWORK_DEGRADED"));
  ASSERT_EQ(reps[1].duration_ms, std::int64_t(400));
  PASS();
}

// ==================== Consumer / Determinism Tests ====================

static void test_multiple_consumers() {
  TEST("onRepresentation: multiples consumidores");
  Universal u;
  int callsA = 0;
  int callsB = 0;
  u.onRepresentation([&](const Representation&) { callsA++; });
  u.onRepresentation([&](const Representation&) { callsB++; });
  ASSERT_EQ(u.emitEvent(semantic("opened", 1, 100)), SubmitResult::Accepted);
  ASSERT_EQ(u.emitEvent(semantic("cleared", 2, 400)), SubmitResult::Accepted);
  ASSERT_EQ(callsA, 2);
  ASSERT_EQ(callsB, 2);
  PASS();
}

static std::vector<std::string> runScenario(Universal& u) {
  std::vector<std::string> out;
  u.onRepresentation([&](const Representation& r) { out.push_back(repStr(r)); });
  u.observe(rawObs(1, 100));
  u.observe(rawObs(2, 150));
  u.emitEvent(semantic("opened", 3, 200));
  u.observe(rawObs(4, 300));
  u.emitEvent(semantic("opened", 5, 350));
  u.emitEvent(semantic("cleared", 6, 900));
  u.emitEvent(semantic("cleared", 7, 950));
  return out;
}

static void test_determinism() {
  TEST("Determinismo: misma entrada produce misma salida");
  Universal a;
  Universal b;
  auto ra = runScenario(a);
  auto rb = runScenario(b);
  ASSERT_EQ(ra.size(), std::size_t(2));
  ASSERT_EQ(ra.size(), rb.size());
  for (std::size_t i = 0; i < ra.size(); ++i) {
    ASSERT_EQ(ra[i], rb[i]);
  }
  ASSERT_EQ(ra[1].find("Closed") != std::string::npos, true);
  PASS();
}

static void test_reset() {
  TEST("reset: limpia estado y conserva suscriptores");
  Universal u;
  int calls = 0;
  u.onRepresentation([&](const Representation&) { calls++; });
  u.observe(rawObs(1, 100));
  u.emitEvent(semantic("opened", 2, 200));
  u.reset();
  ASSERT_EQ(u.historySize(), std::size_t(0));
  ASSERT_EQ(u.activeConditionCount(), std::size_t(0));
  ASSERT_FALSE(u.observationAggregate("cpu0").has_value());
  ASSERT_EQ(u.emitEvent(semantic("cleared", 3, 300)), SubmitResult::Ignored);
  ASSERT_EQ(calls, 1);
  u.emitEvent(semantic("opened", 4, 400));
  ASSERT_EQ(calls, 2);
  PASS();
}

#ifndef MONIX_KERNEL_BUILD
int main() {
  printf("=== Universal Tests ===\n");
  test_submit_result_names();
  test_transition_kind_names();
  test_condition_key();
  test_observe_valid();
  test_observe_rejects_derived_event();
  test_observe_rejects_missing_entity();
  test_observe_rejects_non_finite_values();
  test_observe_rejects_bad_time();
  test_emit_rejects_not_derived();
  test_emit_rejects_missing_action();
  test_emit_rejects_bad_action_name();
  test_emit_rejects_missing_entity();
  test_observations_alone_never_open();
  test_open_close_cycle();
  test_duplicate_open_suppressed();
  test_close_without_open_ignored();
  test_evidence_precursor_included();
  test_evidence_fallback_when_no_observations();
  test_evidence_notable_capped();
  test_history_cap_aggregate_survives();
  test_multiple_consumers();
  test_determinism();
  test_reset();
  test_cpu_threshold_flow();
  test_state_changed_without_condition();
  test_state_payload_validation();
  test_emit_rejects_non_finite_values();
  test_state_updates_while_suppressed();
  test_simultaneous_conditions();
  test_entity_isolation_pid_reuse();
  test_state_history_cap();
  test_close_type_mismatch_needs_condition_payload();
  printf("\n=== Results: %d passed, %d failed ===\n", gPassed, gFailed);
  return gFailed > 0 ? 1 : 0;
}
#endif

#ifdef MONIX_KERNEL_BUILD
int GetFailedCount_UniversalTests() { return gFailed; }

struct KTestEntry {
  const char* display_name;
  void (*func)();
};

static const KTestEntry s_ktests[] = {
  {"SubmitResult: names", test_submit_result_names},
  {"TransitionKind: names", test_transition_kind_names},
  {"Condition key format", test_condition_key},
  {"observe: valid accepted", test_observe_valid},
  {"observe: rejects derived", test_observe_rejects_derived_event},
  {"observe: rejects entity", test_observe_rejects_missing_entity},
  {"observe: rejects non-finite", test_observe_rejects_non_finite_values},
  {"observe: rejects time", test_observe_rejects_bad_time},
  {"emitEvent: rejects raw", test_emit_rejects_not_derived},
  {"emitEvent: rejects action", test_emit_rejects_missing_action},
  {"emitEvent: rejects action name", test_emit_rejects_bad_action_name},
  {"emitEvent: rejects entity", test_emit_rejects_missing_entity},
  {"Reposo: no open without event", test_observations_alone_never_open},
  {"Ciclo: open close 2 reps", test_open_close_cycle},
  {"Supresion: dup open", test_duplicate_open_suppressed},
  {"Invariante: close w/o open", test_close_without_open_ignored},
  {"Evidencia: precursor", test_evidence_precursor_included},
  {"Evidencia: fallback seq", test_evidence_fallback_when_no_observations},
  {"Evidencia: notable cap 8", test_evidence_notable_capped},
  {"Historial: cap 4096", test_history_cap_aggregate_survives},
  {"onRepresentation: multi", test_multiple_consumers},
  {"Determinismo: replay", test_determinism},
  {"reset: state cleared", test_reset},
  {"CPU_THRESHOLD: umbral y estado", test_cpu_threshold_flow},
  {"Estado: state_changed puro", test_state_changed_without_condition},
  {"Contrato: payload state/condition", test_state_payload_validation},
  {"emitEvent: rejects non-finite", test_emit_rejects_non_finite_values},
  {"Estado: update con open suprimido", test_state_updates_while_suppressed},
  {"Condiciones simultaneas (caso 6)", test_simultaneous_conditions},
  {"Reuso de PID aislado (caso 9)", test_entity_isolation_pid_reuse},
  {"Historial estados: cap 4096", test_state_history_cap},
  {"Cierre con tipos distintos", test_close_type_mismatch_needs_condition_payload},
};

const KTestEntry* GetKTests_Universal() { return s_ktests; }
std::size_t GetKTestCount_Universal() { return sizeof(s_ktests) / sizeof(s_ktests[0]); }
#endif
