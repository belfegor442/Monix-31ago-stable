#include "EventSerializer.hpp"

#include <sstream>
#include <iomanip>
#include <chrono>
#include <cmath>
#include <ctime>
#include <limits>
#include <locale>
#include <vector>

namespace monix::events {

namespace {

void writeIndent(std::ostringstream& ss, int depth) {
  for (int i = 0; i < depth; ++i) ss << "  ";
}

void writeStr(std::ostringstream& ss, const std::string& key,
              const std::string& val, int d, bool last = true) {
  writeIndent(ss, d);
  ss << "\"" << EventSerializer::escapeJsonString(key) << "\": \""
     << EventSerializer::escapeJsonString(val) << "\""
     << (last ? "" : ",") << "\n";
}

void writeU64(std::ostringstream& ss, const std::string& key,
              std::uint64_t val, int d, bool last = true) {
  writeIndent(ss, d);
  ss << "\"" << EventSerializer::escapeJsonString(key) << "\": " << val
     << (last ? "" : ",") << "\n";
}

void writeVal(std::ostringstream& ss, const PayloadValue& val) {
  std::visit([&](const auto& v) {
    using T = std::decay_t<decltype(v)>;
    if constexpr (std::is_same_v<T, std::string>) {
      ss << "\"" << EventSerializer::escapeJsonString(v) << "\"";
    } else if constexpr (std::is_same_v<T, bool>) {
      ss << (v ? "true" : "false");
    } else if constexpr (std::is_same_v<T, double>) {
      ss << std::setprecision(std::numeric_limits<double>::max_digits10) << v;
    } else if constexpr (std::is_same_v<T, std::int64_t>) {
      ss << v;
    } else if constexpr (std::is_same_v<T, std::uint64_t>) {
      ss << v;
    } else if constexpr (std::is_same_v<T, Timestamp>) {
      ss << v;
    } else {
      ss << "null";
    }
  }, val);
}

}  // namespace

std::string EventSerializer::escapeJsonString(const std::string& s) {
  std::ostringstream out;
  for (char c : s) {
    switch (c) {
      case '\"':  out << "\\\""; break;
      case '\\':  out << "\\\\"; break;
      case '\n':  out << "\\n"; break;
      case '\r':  out << "\\r"; break;
      case '\t':  out << "\\t"; break;
      default:
        if (static_cast<unsigned char>(c) < 0x20) {
          out << "\\u" << std::hex << std::setw(4) << std::setfill('0')
              << static_cast<int>(static_cast<unsigned char>(c));
        } else {
          out << c;
        }
    }
  }
  return out.str();
}

std::string EventSerializer::timestampToJson(Timestamp ts) {
  std::int64_t seconds = ts / 1000;
  std::int64_t remainder = ts % 1000;
  if (remainder < 0) { --seconds; remainder += 1000; }
  if (static_cast<long double>(seconds) < std::numeric_limits<std::time_t>::lowest() ||
      static_cast<long double>(seconds) > std::numeric_limits<std::time_t>::max()) return {};
  const auto time_t_val = static_cast<std::time_t>(seconds);
  std::tm utc{};
#ifdef _WIN32
  if (gmtime_s(&utc, &time_t_val) != 0) return {};
#else
  if (!gmtime_r(&time_t_val, &utc)) return {};
#endif
  if (utc.tm_year < -1899 || utc.tm_year > 8099) return {};
  std::ostringstream ss;
  ss.imbue(std::locale::classic());
  ss << std::put_time(&utc, "%Y-%m-%dT%H:%M:%S") << "."
     << std::setw(3) << std::setfill('0') << remainder << "Z";
  return ss.str();
}

std::string EventSerializer::serialize(const Event& event) {
  std::string output;
  EventErrorDetail err = serializeTo(event, output);
  if (err.hasError()) return "{}";
  return output;
}

EventErrorDetail EventSerializer::serializeTo(const Event& event, std::string& output) {
  if (!event.id.isValid())
    return EventErrorDetail(EventError::InvalidEventId, "Event ID is invalid");
  if (!event.type.isValid())
    return EventErrorDetail(EventError::MissingEventType, "Event type is invalid");
  if (!event.time.isValid())
    return EventErrorDetail(EventError::InvalidTimestamp, "Event timestamps are invalid");
  if (timestampToJson(event.time.occurrence).empty() ||
      timestampToJson(event.time.ingestion).empty())
    return EventErrorDetail(EventError::InvalidTimestamp, "Event timestamp is out of range");

  const auto valuesAreValid = [](const auto& entries) {
    for (const auto& entry : entries) {
      if (entry.first.size() > EventMetadata::kMaxValueSize) return false;
      if (const auto* value = std::get_if<std::string>(&entry.second);
          value && value->size() > EventMetadata::kMaxValueSize) return false;
      if (const auto* value = std::get_if<double>(&entry.second);
          value && !std::isfinite(*value)) return false;
    }
    return true;
  };
  if (!valuesAreValid(event.payload.entries) || !valuesAreValid(event.metadata.entries))
    return EventErrorDetail(EventError::InvalidPayload, "Invalid or oversized payload value");
  if (event.payload.size() > EventPayload::kMaxEntries)
    return EventErrorDetail(EventError::PayloadTooLarge, "Event payload exceeds limits");
  if (event.metadata.size() > EventMetadata::kMaxEntries)
    return EventErrorDetail(EventError::MetadataTooLarge, "Event metadata exceeds limits");

  std::ostringstream ss;
  ss.imbue(std::locale::classic());
  int d = 0;

  ss << "{\n";
  ++d;
  writeIndent(ss, d);
  ss << "\"schema\": {\n";
  ++d;
  writeStr(ss, "name", event.provenance.schema_name, d, false);
  writeU64(ss, "version", event.provenance.schema_version, d);
  --d;
  writeIndent(ss, d);
  ss << "},\n";

  writeStr(ss, "id", event.id.toString(), d, false);
  writeU64(ss, "sequence", event.sequence, d, false);

  ss << "\"time\": {\n";
  ++d;
  writeStr(ss, "occurrence", timestampToJson(event.time.occurrence), d, false);
  writeStr(ss, "ingestion", timestampToJson(event.time.ingestion), d);
  --d;
  writeIndent(ss, d);
  ss << "},\n";
  if (event.monotonic_time) {
    writeU64(ss, "monotonic_time", event.monotonic_time->nanoseconds, d, false);
  }

  ss << "\"type\": {\n";
  ++d;
  writeStr(ss, "namespace", event.type.namespace_name, d, false);
  writeStr(ss, "name", event.type.name, d, false);
  writeU64(ss, "id", event.type.numeric_id, d);
  --d;
  writeIndent(ss, d);
  ss << "},\n";

  writeStr(ss, "severity", EventSeverityName(event.severity), d, false);

  ss << "\"source\": {\n";
  ++d;
  writeStr(ss, "id", event.source.id, d, false);
  writeStr(ss, "name", event.source.name, d, false);
  writeStr(ss, "version", event.source.version, d, false);
  writeStr(ss, "kind", SourceKindName(event.source.kind), d);
  --d;
  writeIndent(ss, d);
  ss << "},\n";

  if (event.actor) {
    ss << "\"actor\": {\n";
    ++d;
    writeStr(ss, "id", event.actor->id, d, false);
    const bool hasOptional = event.actor->name || event.actor->username ||
                             event.actor->process_id || event.actor->session_id;
    writeStr(ss, "kind", ActorKindName(event.actor->kind), d, hasOptional ? false : true);
    const bool nameLast = event.actor->name && !event.actor->username &&
                          !event.actor->process_id && !event.actor->session_id;
    if (event.actor->name) writeStr(ss, "name", *event.actor->name, d, nameLast);
    const bool usernameLast = event.actor->username && !event.actor->process_id &&
                              !event.actor->session_id;
    if (event.actor->username) writeStr(ss, "username", *event.actor->username, d, usernameLast);
    if (event.actor->process_id) {
      writeIndent(ss, d);
      ss << "\"process_id\": " << *event.actor->process_id
         << (event.actor->session_id ? ",\n" : "\n");
    }
    if (event.actor->session_id) writeStr(ss, "session_id", *event.actor->session_id, d);
    --d;
    writeIndent(ss, d);
    ss << "},\n";
  }

  if (event.entity) {
    ss << "\"entity\": {\n";
    ++d;
    writeStr(ss, "id", event.entity->id, d, false);
    writeStr(ss, "kind", EntityKindName(event.entity->kind), d, !event.entity->name.has_value());
    if (event.entity->name) writeStr(ss, "name", *event.entity->name, d);
    --d;
    writeIndent(ss, d);
    ss << "},\n";
  }

  if (event.action) {
    ss << "\"action\": {\n";
    ++d;
    if (event.action->numeric_id) {
      writeStr(ss, "name", event.action->name, d, false);
      writeU64(ss, "numeric_id", *event.action->numeric_id, d);
    } else writeStr(ss, "name", event.action->name, d);
    --d;
    writeIndent(ss, d);
    ss << "},\n";
  }

  if (event.correlation.hasAny()) {
    ss << "\"correlation\": {\n";
    ++d;
    std::vector<std::pair<std::string, std::string>> fields;
    if (event.correlation.correlation_id)
      fields.emplace_back("correlation_id", *event.correlation.correlation_id);
    if (event.correlation.parent_event_id)
      fields.emplace_back("parent_event_id", event.correlation.parent_event_id->toString());
    if (event.correlation.activity_id)
      fields.emplace_back("activity_id", *event.correlation.activity_id);
    if (event.correlation.session_id)
      fields.emplace_back("session_id", *event.correlation.session_id);
    if (event.correlation.request_id)
      fields.emplace_back("request_id", *event.correlation.request_id);
    for (std::size_t i = 0; i < fields.size(); ++i)
      writeStr(ss, fields[i].first, fields[i].second, d, i + 1 == fields.size());
    --d;
    writeIndent(ss, d);
    ss << "},\n";
  }

  ss << "\"provenance\": {\n";
  ++d;
  writeStr(ss, "source_id", event.provenance.source_id, d, false);
  writeStr(ss, "collector", event.provenance.collector_name, d, false);
  writeStr(ss, "collector_version", event.provenance.collector_version, d, false);
  writeStr(ss, "kind", ProvenanceKindName(event.provenance.kind), d);
  --d;
  writeIndent(ss, d);
  ss << "},\n";

  if (event.flags != EventFlags::None) {
    writeU64(ss, "flags", static_cast<std::uint32_t>(event.flags), d, false);
  }

  ss << "\"payload\": {\n";
  ++d;
  for (std::size_t i = 0; i < event.payload.size(); ++i) {
    writeIndent(ss, d);
    ss << "\"" << escapeJsonString(event.payload.entries[i].first) << "\": ";
    writeVal(ss, event.payload.entries[i].second);
    ss << (i + 1 < event.payload.size() ? "," : "") << "\n";
  }
  --d;
  writeIndent(ss, d);
  ss << "},\n";

  ss << "\"metadata\": {\n";
  ++d;
  for (std::size_t i = 0; i < event.metadata.size(); ++i) {
    writeIndent(ss, d);
    ss << "\"" << escapeJsonString(event.metadata.entries[i].first) << "\": ";
    writeVal(ss, event.metadata.entries[i].second);
    ss << (i + 1 < event.metadata.size() ? "," : "") << "\n";
  }
  --d;
  writeIndent(ss, d);
  ss << "}\n";

  --d;
  ss << "}\n";

  output = ss.str();
  if (output.size() > Event::kMaxPayloadSize)
    return EventErrorDetail(EventError::EventTooLarge, "Serialized event exceeds maximum size");
  return EventErrorDetail();
}

}  // namespace monix::events
