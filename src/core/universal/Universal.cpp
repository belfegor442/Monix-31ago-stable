#include "Universal.hpp"

#include <algorithm>
#include <cmath>
#include <variant>

namespace monix::universal {

const char* SubmitResultName(SubmitResult r) {
  switch (r) {
    case SubmitResult::Accepted: return "Accepted";
    case SubmitResult::Invalid: return "Invalid";
    case SubmitResult::Suppressed: return "Suppressed";
    case SubmitResult::Ignored: return "Ignored";
  }
  return "Unknown";
}

const char* TransitionKindName(TransitionKind k) {
  switch (k) {
    case TransitionKind::Opened: return "Opened";
    case TransitionKind::Closed: return "Closed";
  }
  return "Unknown";
}

static bool validTime(const events::EventTime& t) {
  return t.occurrence > 0 && t.ingestion > 0;
}

static std::string toLowerAscii(std::string s) {
  for (char& c : s) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return s;
}

static bool readNumber(const events::EventPayload& payload, const char* key, double& out) {
  const events::PayloadValue* v = payload.get(key);
  if (!v) return false;
  if (const auto* d = std::get_if<double>(v)) {
    if (!std::isfinite(*d)) return false;
    out = *d;
    return true;
  }
  if (const auto* i = std::get_if<std::int64_t>(v)) { out = static_cast<double>(*i); return true; }
  if (const auto* u = std::get_if<std::uint64_t>(v)) { out = static_cast<double>(*u); return true; }
  return false;
}

static bool validNumericValue(const events::EventPayload& payload, const char* key) {
  const events::PayloadValue* value = payload.get(key);
  const auto* number = value ? std::get_if<double>(value) : nullptr;
  return !number || std::isfinite(*number);
}

static void applyValue(const events::Event& ev, Representation& r) {
  double v = 0.0;
  double pv = 0.0;
  if (readNumber(ev.payload, "value", v)) {
    r.has_value = true;
    r.value = v;
  }
  if (readNumber(ev.payload, "prev_value", pv)) {
    r.has_value = true;
    r.prev_value = pv;
  }
}

static void noteNotable(Evidence& e, std::uint64_t sequence) {
  if (e.notable_sequences.size() < Evidence::kMaxNotableSequences) {
    e.notable_sequences.push_back(sequence);
  }
  if (sequence > e.last_sequence) e.last_sequence = sequence;
}

std::string Universal::makeConditionKey(const events::EventType& type, const events::EntityRef& entity) {
  return type.qualifiedName() + "/" + entity.id;
}

std::string Universal::conditionTypeOf(const events::Event& semantic_event) {
  if (semantic_event.payload.has("condition")) {
    return semantic_event.payload.getString("condition");
  }
  return semantic_event.qualifiedType();
}

void Universal::applyStateTransition(const events::Event& semantic_event, const std::string& entity_id) {
  const std::string variable = semantic_event.payload.getString("state_var");
  const std::string value = semantic_event.payload.getString("state");

  EntityState& es = entity_states_[entity_id];
  if (es.entity_id.empty()) es.entity_id = entity_id;

  auto it = es.variables.find(variable);
  if (it != es.variables.end() && it->second.current == value) return;

  StateTransition tr;
  tr.entity_id = entity_id;
  tr.variable = variable;
  tr.from = (it != es.variables.end()) ? it->second.current : std::string();
  tr.to = value;
  tr.occurrence_ms = semantic_event.time.occurrence;
  tr.observed_ms = semantic_event.time.ingestion;
  tr.sequence = semantic_event.sequence;

  if (it == es.variables.end()) {
    StateVariable sv;
    sv.variable = variable;
    sv.current = value;
    sv.since_ms = tr.occurrence_ms;
    sv.sequence = tr.sequence;
    es.variables.emplace(variable, std::move(sv));
  } else {
    it->second.previous = it->second.current;
    it->second.current = value;
    it->second.since_ms = tr.occurrence_ms;
    it->second.sequence = tr.sequence;
  }

  state_history_.push_back(std::move(tr));
  while (state_history_.size() > kMaxStateHistory) state_history_.pop_front();
}

SubmitResult Universal::observe(const events::Event& observation) {
  if (!observation.isRaw()) return SubmitResult::Invalid;
  if (!observation.type.isValid()) return SubmitResult::Invalid;
  if (!observation.entity || !observation.entity->isValid()) return SubmitResult::Invalid;
  if (!validTime(observation.time)) return SubmitResult::Invalid;
  if (!validNumericValue(observation.payload, "value") ||
      !validNumericValue(observation.payload, "prev_value")) {
    return SubmitResult::Invalid;
  }

  std::lock_guard<std::mutex> lock(mutex_);

  auto& agg = aggregates_[observation.entity->id];
  if (agg.count == 0) {
    agg.first_sequence = observation.sequence;
    agg.first_time_ms = observation.time.occurrence;
  }
  agg.count += 1;
  agg.last_sequence = observation.sequence;
  agg.last_time_ms = observation.time.occurrence;

  history_.push_back(HistoryEntry{observation.sequence, observation.time.occurrence,
                                  observation.time.ingestion, observation.entity->id,
                                  observation.qualifiedType()});
  while (history_.size() > kMaxHistory) history_.pop_front();

  return SubmitResult::Accepted;
}

SubmitResult Universal::emitEvent(const events::Event& semantic_event) {
  if (!semantic_event.isDerived()) return SubmitResult::Invalid;
  if (!semantic_event.type.isValid()) return SubmitResult::Invalid;
  if (!semantic_event.entity || !semantic_event.entity->isValid()) return SubmitResult::Invalid;
  if (!semantic_event.action || !semantic_event.action->isValid()) return SubmitResult::Invalid;
  if (!validTime(semantic_event.time)) return SubmitResult::Invalid;
  if (!validNumericValue(semantic_event.payload, "value") ||
      !validNumericValue(semantic_event.payload, "prev_value")) {
    return SubmitResult::Invalid;
  }

  const std::string action = toLowerAscii(semantic_event.action->name);
  if (action != "opened" && action != "cleared" && action != "state_changed") {
    return SubmitResult::Invalid;
  }

  const bool has_state_var = semantic_event.payload.has("state_var");
  const bool has_state = semantic_event.payload.has("state");
  if (has_state_var != has_state) return SubmitResult::Invalid;
  if (has_state_var) {
    if (semantic_event.payload.getString("state_var").empty() ||
        semantic_event.payload.getString("state").empty()) {
      return SubmitResult::Invalid;
    }
  }
  if (action == "state_changed" && !has_state_var) return SubmitResult::Invalid;
  if (semantic_event.payload.has("condition") &&
      semantic_event.payload.getString("condition").empty()) {
    return SubmitResult::Invalid;
  }

  std::optional<Representation> rep;
  std::vector<RepresentationHandler> handlers;
  const std::string entity_id = semantic_event.entity->id;

  {
    std::lock_guard<std::mutex> lock(mutex_);

    if (has_state_var) applyStateTransition(semantic_event, entity_id);

    if (action != "state_changed") {
      const std::string situation = conditionTypeOf(semantic_event);
      const std::string key = situation + "/" + entity_id;
      auto it = conditions_.find(key);

      if (action == "opened") {
        if (it != conditions_.end()) {
          ActiveCondition& c = it->second;
          c.semantic_event_count += 1;
          c.evidence.semantic_event_count = c.semantic_event_count;
          noteNotable(c.evidence, semantic_event.sequence);
          return SubmitResult::Suppressed;
        }

        ActiveCondition c;
        c.condition_id = "cond-" + std::to_string(next_condition_id_++);
        c.condition_key = key;
        c.situation = situation;
        c.subject = entity_id;
        c.opened_sequence = semantic_event.sequence;
        c.opened_time_ms = semantic_event.time.occurrence;
        c.opened_observed_ms = semantic_event.time.ingestion;
        c.semantic_event_count = 1;

        auto ait = aggregates_.find(c.subject);
        if (ait != aggregates_.end()) {
          c.evidence.first_sequence = ait->second.first_sequence;
          c.evidence.last_sequence = ait->second.last_sequence;
          c.evidence.observation_count = ait->second.count;
        } else {
          c.evidence.first_sequence = semantic_event.sequence;
          c.evidence.last_sequence = semantic_event.sequence;
        }
        noteNotable(c.evidence, semantic_event.sequence);
        c.evidence.semantic_event_count = c.semantic_event_count;

        Representation r;
        r.condition_id = c.condition_id;
        r.subject = c.subject;
        r.situation = c.situation;
        r.transition = TransitionKind::Opened;
        r.transition_time_ms = c.opened_time_ms;
        r.observed_time_ms = c.opened_observed_ms;
        r.evidence = c.evidence;
        applyValue(semantic_event, r);

        conditions_.emplace(key, std::move(c));

        EntityState& es = entity_states_[entity_id];
        if (es.entity_id.empty()) es.entity_id = entity_id;
        es.active_conditions.push_back(key);

        rep = r;
      } else {
        if (it == conditions_.end()) return SubmitResult::Ignored;

        ActiveCondition c = std::move(it->second);
        conditions_.erase(it);

        auto eit = entity_states_.find(entity_id);
        if (eit != entity_states_.end()) {
          auto& vec = eit->second.active_conditions;
          vec.erase(std::remove(vec.begin(), vec.end(), c.condition_key), vec.end());
        }

        c.semantic_event_count += 1;

        auto ait = aggregates_.find(c.subject);
        if (ait != aggregates_.end()) {
          if (c.evidence.first_sequence == 0) c.evidence.first_sequence = ait->second.first_sequence;
          c.evidence.last_sequence = ait->second.last_sequence;
          c.evidence.observation_count = ait->second.count;
        }
        noteNotable(c.evidence, semantic_event.sequence);
        c.evidence.semantic_event_count = c.semantic_event_count;

        Representation r;
        r.condition_id = c.condition_id;
        r.subject = c.subject;
        r.situation = c.situation;
        r.transition = TransitionKind::Closed;
        r.transition_time_ms = semantic_event.time.occurrence;
        r.observed_time_ms = semantic_event.time.ingestion;
        const std::int64_t duration = semantic_event.time.occurrence - c.opened_time_ms;
        r.duration_ms = duration > 0 ? duration : 0;
        r.evidence = c.evidence;
        applyValue(semantic_event, r);

        rep = r;
      }
    }

    handlers = handlers_;
  }

  if (rep) {
    for (const auto& h : handlers) {
      if (h) h(*rep);
    }
  }
  return SubmitResult::Accepted;
}

void Universal::onRepresentation(RepresentationHandler handler) {
  if (!handler) return;
  std::lock_guard<std::mutex> lock(mutex_);
  handlers_.push_back(std::move(handler));
}

std::size_t Universal::activeConditionCount() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return conditions_.size();
}

std::optional<ActiveCondition> Universal::activeCondition(const std::string& condition_key) const {
  std::lock_guard<std::mutex> lock(mutex_);
  auto it = conditions_.find(condition_key);
  if (it == conditions_.end()) return std::nullopt;
  return it->second;
}

std::size_t Universal::historySize() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return history_.size();
}

std::optional<EntityObservationAggregate> Universal::observationAggregate(const std::string& entity_id) const {
  std::lock_guard<std::mutex> lock(mutex_);
  auto it = aggregates_.find(entity_id);
  if (it == aggregates_.end()) return std::nullopt;
  return it->second;
}

std::optional<EntityState> Universal::entityState(const std::string& entity_id) const {
  std::lock_guard<std::mutex> lock(mutex_);
  auto it = entity_states_.find(entity_id);
  if (it == entity_states_.end()) return std::nullopt;
  return it->second;
}

std::vector<std::string> Universal::activeConditionKeys(const std::string& entity_id) const {
  std::lock_guard<std::mutex> lock(mutex_);
  auto it = entity_states_.find(entity_id);
  if (it == entity_states_.end()) return {};
  return it->second.active_conditions;
}

std::size_t Universal::stateHistorySize() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return state_history_.size();
}

void Universal::reset() {
  std::lock_guard<std::mutex> lock(mutex_);
  conditions_.clear();
  aggregates_.clear();
  entity_states_.clear();
  history_.clear();
  state_history_.clear();
  next_condition_id_ = 1;
}

}  // namespace monix::universal
