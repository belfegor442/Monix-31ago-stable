#include "EventDeserializer.hpp"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <limits>
#include <map>
#include <string>
#include <type_traits>
#include <vector>

namespace monix::events {
namespace {

struct JsonValue {
  enum Type { Null, Bool, Number, String, Array, Object } type = Null;
  bool bool_value = false;
  std::string text;
  std::vector<JsonValue> array;
  std::map<std::string, JsonValue> object;

  const JsonValue* find(const char* key) const {
    if (type != Object) return nullptr;
    const auto it = object.find(key);
    return it == object.end() ? nullptr : &it->second;
  }
};

struct JsonParser {
  const char* data;
  std::size_t length;
  std::size_t position = 0;
  bool valid = true;

  void whitespace() {
    while (position < length && (data[position] == ' ' || data[position] == '\n' ||
           data[position] == '\r' || data[position] == '\t')) ++position;
  }

  bool consume(char expected) {
    whitespace();
    if (position >= length || data[position] != expected) return false;
    ++position;
    return true;
  }

  bool hex4(unsigned int& value) {
    if (length - position < 4) return false;
    value = 0;
    for (int i = 0; i < 4; ++i) {
      const char c = data[position++];
      value <<= 4;
      if (c >= '0' && c <= '9') value |= static_cast<unsigned int>(c - '0');
      else if (c >= 'a' && c <= 'f') value |= static_cast<unsigned int>(c - 'a' + 10);
      else if (c >= 'A' && c <= 'F') value |= static_cast<unsigned int>(c - 'A' + 10);
      else return false;
    }
    return true;
  }

  static void appendUtf8(std::string& out, unsigned int cp) {
    if (cp <= 0x7f) out.push_back(static_cast<char>(cp));
    else if (cp <= 0x7ff) {
      out.push_back(static_cast<char>(0xc0 | (cp >> 6)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
    } else if (cp <= 0xffff) {
      out.push_back(static_cast<char>(0xe0 | (cp >> 12)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3f)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
    } else {
      out.push_back(static_cast<char>(0xf0 | (cp >> 18)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3f)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3f)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
    }
  }

  bool parseString(std::string& out) {
    if (!consume('"')) return false;
    while (position < length) {
      const unsigned char c = static_cast<unsigned char>(data[position++]);
      if (c == '"') return true;
      if (c < 0x20) return false;
      if (c != '\\') {
        out.push_back(static_cast<char>(c));
        continue;
      }
      if (position >= length) return false;
      switch (data[position++]) {
        case '"': out.push_back('"'); break;
        case '\\': out.push_back('\\'); break;
        case '/': out.push_back('/'); break;
        case 'b': out.push_back('\b'); break;
        case 'f': out.push_back('\f'); break;
        case 'n': out.push_back('\n'); break;
        case 'r': out.push_back('\r'); break;
        case 't': out.push_back('\t'); break;
        case 'u': {
          unsigned int cp = 0;
          if (!hex4(cp)) return false;
          if (cp >= 0xd800 && cp <= 0xdbff) {
            if (length - position < 6 || data[position] != '\\' || data[position + 1] != 'u')
              return false;
            position += 2;
            unsigned int low = 0;
            if (!hex4(low) || low < 0xdc00 || low > 0xdfff) return false;
            cp = 0x10000 + ((cp - 0xd800) << 10) + (low - 0xdc00);
          } else if (cp >= 0xdc00 && cp <= 0xdfff) return false;
          appendUtf8(out, cp);
          break;
        }
        default: return false;
      }
    }
    return false;
  }

  bool parseNumber(JsonValue& value) {
    const std::size_t start = position;
    if (position < length && data[position] == '-') ++position;
    if (position >= length) return false;
    if (data[position] == '0') {
      ++position;
      if (position < length && data[position] >= '0' && data[position] <= '9') return false;
    } else {
      if (data[position] < '1' || data[position] > '9') return false;
      while (position < length && data[position] >= '0' && data[position] <= '9') ++position;
    }
    if (position < length && data[position] == '.') {
      ++position;
      const std::size_t digits = position;
      while (position < length && data[position] >= '0' && data[position] <= '9') ++position;
      if (digits == position) return false;
    }
    if (position < length && (data[position] == 'e' || data[position] == 'E')) {
      ++position;
      if (position < length && (data[position] == '+' || data[position] == '-')) ++position;
      const std::size_t digits = position;
      while (position < length && data[position] >= '0' && data[position] <= '9') ++position;
      if (digits == position) return false;
    }
    value.type = JsonValue::Number;
    value.text.assign(data + start, position - start);
    return true;
  }

  bool parseValue(JsonValue& value, unsigned int depth = 0) {
    if (depth > 128) return false;
    whitespace();
    if (position >= length) return false;
    const char c = data[position];
    if (c == '"') {
      value.type = JsonValue::String;
      return parseString(value.text);
    }
    if (c == '{') {
      ++position;
      value.type = JsonValue::Object;
      whitespace();
      if (consume('}')) return true;
      while (valid) {
        std::string key;
        if (!parseString(key) || !consume(':')) return false;
        JsonValue child;
        if (!parseValue(child, depth + 1) || !value.object.emplace(std::move(key), std::move(child)).second)
          return false;
        whitespace();
        if (consume('}')) return true;
        if (!consume(',')) return false;
      }
      return false;
    }
    if (c == '[') {
      ++position;
      value.type = JsonValue::Array;
      whitespace();
      if (consume(']')) return true;
      while (true) {
        JsonValue child;
        if (!parseValue(child, depth + 1)) return false;
        value.array.push_back(std::move(child));
        whitespace();
        if (consume(']')) return true;
        if (!consume(',')) return false;
      }
    }
    if (c == 't' && length - position >= 4 &&
        std::string(data + position, 4) == "true") {
      position += 4; value.type = JsonValue::Bool; value.bool_value = true; return true;
    }
    if (c == 'f' && length - position >= 5 &&
        std::string(data + position, 5) == "false") {
      position += 5; value.type = JsonValue::Bool; value.bool_value = false; return true;
    }
    if (c == 'n' && length - position >= 4 &&
        std::string(data + position, 4) == "null") {
      position += 4; value.type = JsonValue::Null; return true;
    }
    return parseNumber(value);
  }
};

bool stringValue(const JsonValue* value, std::string& out) {
  if (!value || value->type != JsonValue::String) return false;
  out = value->text;
  return true;
}

bool optionalString(const JsonValue* value, std::string& out) {
  return !value || stringValue(value, out);
}

template<typename T>
bool integerValue(const JsonValue* value, T& out) {
  if (!value || value->type != JsonValue::Number ||
      value->text.find_first_of(".eE") != std::string::npos) return false;
  char* end = nullptr;
  errno = 0;
  if constexpr (std::is_signed<T>::value) {
    const long long parsed = std::strtoll(value->text.c_str(), &end, 10);
    if (errno == ERANGE || end != value->text.c_str() + value->text.size() ||
        parsed < static_cast<long long>(std::numeric_limits<T>::min()) ||
        parsed > static_cast<long long>(std::numeric_limits<T>::max())) return false;
    out = static_cast<T>(parsed);
  } else {
    if (!value->text.empty() && value->text[0] == '-') return false;
    const unsigned long long parsed = std::strtoull(value->text.c_str(), &end, 10);
    if (errno == ERANGE || end != value->text.c_str() + value->text.size() ||
        parsed > static_cast<unsigned long long>(std::numeric_limits<T>::max())) return false;
    out = static_cast<T>(parsed);
  }
  return true;
}

bool payloadValue(const JsonValue& input, PayloadValue& output) {
  switch (input.type) {
    case JsonValue::String: output = input.text; return true;
    case JsonValue::Bool: output = input.bool_value; return true;
    case JsonValue::Number: {
      if (input.text.find_first_of(".eE") != std::string::npos) {
        char* end = nullptr;
        errno = 0;
        const double parsed = std::strtod(input.text.c_str(), &end);
        if (errno == ERANGE || end != input.text.c_str() + input.text.size() ||
            !std::isfinite(parsed)) return false;
        output = parsed;
      } else if (!input.text.empty() && input.text[0] == '-') {
        std::int64_t parsed;
        if (!integerValue(&input, parsed)) return false;
        output = parsed;
      } else {
        std::uint64_t parsed;
        if (!integerValue(&input, parsed)) return false;
        if (parsed <= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
          output = static_cast<std::int64_t>(parsed);
        else output = parsed;
      }
      return true;
    }
    default: return false;
  }
}

bool parseIsoTimestamp(const JsonValue* value, Timestamp& output) {
  std::string s;
  if (!stringValue(value, s) || s.size() < 20) return false;
  auto digit = [&](std::size_t p) { return p < s.size() && s[p] >= '0' && s[p] <= '9'; };
  const std::size_t fixed[] = {0,1,2,3,5,6,8,9,11,12,14,15,17,18};
  for (std::size_t p : fixed) if (!digit(p)) return false;
  if (s[4] != '-' || s[7] != '-' || s[10] != 'T' || s[13] != ':' || s[16] != ':') return false;
  auto two = [&](std::size_t p) { return (s[p] - '0') * 10 + (s[p + 1] - '0'); };
  std::tm tm{};
  tm.tm_year = (s[0] - '0') * 1000 + (s[1] - '0') * 100 + (s[2] - '0') * 10 + s[3] - '0' - 1900;
  tm.tm_mon = two(5) - 1; tm.tm_mday = two(8);
  tm.tm_hour = two(11); tm.tm_min = two(14); tm.tm_sec = two(17);
  if (tm.tm_year < -1899 || tm.tm_year > 8099 ||
      tm.tm_mon < 0 || tm.tm_mon > 11 || tm.tm_mday < 1 || tm.tm_mday > 31 ||
      tm.tm_hour > 23 || tm.tm_min > 59 || tm.tm_sec > 59) return false;
  const std::tm requested = tm;
  std::size_t p = 19;
  int millis = 0;
  if (p < s.size() && s[p] == '.') {
    ++p;
    const std::size_t start = p;
    int place = 100;
    while (p < s.size() && digit(p)) {
      if (place) { millis += (s[p] - '0') * place; place /= 10; }
      ++p;
    }
    if (start == p) return false;
  }
  int offset_minutes = 0;
  if (p < s.size() && s[p] == 'Z') ++p;
  else if (p < s.size() && (s[p] == '+' || s[p] == '-')) {
    const int sign = s[p++] == '+' ? 1 : -1;
    if (p + 5 != s.size() || !digit(p) || !digit(p + 1) || s[p + 2] != ':' ||
        !digit(p + 3) || !digit(p + 4)) return false;
    const int hours = two(p), minutes = two(p + 3);
    if (hours > 23 || minutes > 59) return false;
    offset_minutes = sign * (hours * 60 + minutes);
    p += 5;
  } else return false;
  if (p != s.size()) return false;
#ifdef _WIN32
  const std::time_t seconds = _mkgmtime(&tm);
#else
  const std::time_t seconds = timegm(&tm);
#endif
  if (seconds == static_cast<std::time_t>(-1)) return false;
  std::tm normalized{};
#ifdef _WIN32
  gmtime_s(&normalized, &seconds);
#else
  gmtime_r(&seconds, &normalized);
#endif
  if (normalized.tm_year != requested.tm_year || normalized.tm_mon != requested.tm_mon ||
      normalized.tm_mday != requested.tm_mday || normalized.tm_hour != requested.tm_hour ||
      normalized.tm_min != requested.tm_min || normalized.tm_sec != requested.tm_sec) return false;
  const long double total = (static_cast<long double>(seconds) - offset_minutes * 60.0L) * 1000 + millis;
  if (total < std::numeric_limits<Timestamp>::min() ||
      total > std::numeric_limits<Timestamp>::max()) return false;
  output = static_cast<Timestamp>(total);
  return true;
}

EventErrorDetail parsePayload(const JsonValue* object, EventPayload& out) {
  if (!object) return {};
  if (object->type != JsonValue::Object || object->object.size() > 1024)
    return EventErrorDetail(EventError::InvalidPayload, "Invalid or oversized payload");
  for (const auto& entry : object->object) {
    PayloadValue value;
    if (!payloadValue(entry.second, value))
      return EventErrorDetail(EventError::InvalidPayload, "Unsupported or out-of-range payload value", entry.first);
    if (!out.set(entry.first, std::move(value)))
      return EventErrorDetail(EventError::PayloadTooLarge, "Payload entry exceeds limits", entry.first);
  }
  return {};
}

EventErrorDetail parseMetadata(const JsonValue* object, EventMetadata& out) {
  if (!object) return {};
  if (object->type != JsonValue::Object || object->object.size() > EventMetadata::kMaxEntries)
    return EventErrorDetail(EventError::MetadataTooLarge, "Invalid or oversized metadata");
  for (const auto& entry : object->object) {
    PayloadValue value;
    if (!payloadValue(entry.second, value) || !out.set(entry.first, std::move(value)))
      return EventErrorDetail(EventError::MetadataTooLarge, "Invalid or oversized metadata value", entry.first);
  }
  return {};
}

EventErrorDetail parseEvent(const JsonValue& root, Event& out) {
  if (root.type != JsonValue::Object)
    return {EventError::DeserializationFailed, "Root is not an object"};
  std::string text;
  if (!stringValue(root.find("id"), text))
    return {EventError::InvalidEventId, "Missing id"};
  out.id = EventId::fromString(text);
  if (!out.id.isValid()) return {EventError::InvalidEventId, "Invalid id format"};
  if (const auto* sequence = root.find("sequence")) {
    if (!integerValue(sequence, out.sequence))
      return {EventError::InvalidFieldFormat, "Invalid sequence", "sequence"};
  }
  if (const auto* time = root.find("time")) {
    if (time->type != JsonValue::Object ||
        !parseIsoTimestamp(time->find("occurrence"), out.time.occurrence) ||
        !parseIsoTimestamp(time->find("ingestion"), out.time.ingestion))
      return {EventError::InvalidTimestamp, "Invalid event timestamp", "time"};
  }
  if (!out.time.isValid()) return {EventError::InvalidTimestamp, "Missing or invalid event timestamps", "time"};
  if (const auto* monotonic = root.find("monotonic_time")) {
    MonotonicTime value;
    if (!integerValue(monotonic, value.nanoseconds))
      return {EventError::InvalidFieldFormat, "Invalid monotonic time", "monotonic_time"};
    out.monotonic_time = value;
  }
  const auto* type = root.find("type");
  if (!type || type->type != JsonValue::Object ||
      !stringValue(type->find("namespace"), out.type.namespace_name) ||
      !stringValue(type->find("name"), out.type.name) ||
      (type->find("id") && !integerValue(type->find("id"), out.type.numeric_id)) ||
      !out.type.isValid())
    return {EventError::MissingEventType, "Missing or invalid type", "type"};
  if (const auto* severity = root.find("severity")) {
    if (!stringValue(severity, text)) return {EventError::InvalidFieldFormat, "Invalid severity", "severity"};
    out.severity = EventSeverityFromString(text.c_str());
  }
  const auto* source = root.find("source");
  if (!source || source->type != JsonValue::Object ||
      !stringValue(source->find("id"), out.source.id) ||
      !optionalString(source->find("name"), out.source.name) ||
      !optionalString(source->find("version"), out.source.version) ||
      !optionalString(source->find("kind"), text))
    return {EventError::MissingSource, "Missing or invalid source", "source"};
  if (source->find("kind")) out.source.kind = SourceKindFromString(text.c_str());
  const auto* actor = root.find("actor");
  if (actor) {
    ActorRef value;
    if (actor->type != JsonValue::Object || !optionalString(actor->find("id"), value.id) ||
        !optionalString(actor->find("kind"), text))
      return {EventError::InvalidFieldFormat, "Invalid actor", "actor"};
    if (actor->find("kind")) value.kind = ActorKindFromString(text.c_str());
    if (const auto* field = actor->find("name")) { if (!stringValue(field, text)) return {EventError::InvalidFieldFormat, "Invalid actor name"}; value.name = text; }
    if (const auto* field = actor->find("username")) { if (!stringValue(field, text)) return {EventError::InvalidFieldFormat, "Invalid actor username"}; value.username = text; }
    if (const auto* field = actor->find("process_id")) { ProcessId id; if (!integerValue(field, id)) return {EventError::InvalidFieldFormat, "Invalid process id"}; value.process_id = id; }
    if (const auto* field = actor->find("session_id")) { if (!stringValue(field, text)) return {EventError::InvalidFieldFormat, "Invalid actor session id"}; value.session_id = text; }
    out.actor = std::move(value);
  }
  const auto* entity = root.find("entity");
  if (entity) {
    EntityRef value;
    if (entity->type != JsonValue::Object || !optionalString(entity->find("id"), value.id) ||
        !optionalString(entity->find("kind"), text))
      return {EventError::InvalidFieldFormat, "Invalid entity", "entity"};
    if (entity->find("kind")) value.kind = EntityKindFromString(text.c_str());
    if (const auto* field = entity->find("name")) { if (!stringValue(field, text)) return {EventError::InvalidFieldFormat, "Invalid entity name"}; value.name = text; }
    out.entity = std::move(value);
  }
  const auto* action = root.find("action");
  if (action) {
    Action value;
    if (action->type != JsonValue::Object || !stringValue(action->find("name"), value.name))
      return {EventError::InvalidFieldFormat, "Invalid action", "action"};
    if (const auto* field = action->find("numeric_id")) { std::uint32_t id; if (!integerValue(field, id)) return {EventError::InvalidFieldFormat, "Invalid action id"}; value.numeric_id = id; }
    out.action = std::move(value);
  }
  const auto* provenance = root.find("provenance");
  if (!provenance || provenance->type != JsonValue::Object ||
      !stringValue(provenance->find("source_id"), out.provenance.source_id) ||
      !optionalString(provenance->find("collector"), out.provenance.collector_name) ||
      !optionalString(provenance->find("collector_version"), out.provenance.collector_version) ||
      !optionalString(provenance->find("kind"), text))
    return {EventError::MissingProvenance, "Missing or invalid provenance", "provenance"};
  if (provenance->find("kind")) out.provenance.kind = ProvenanceKindFromString(text.c_str());
  if (const auto* schema = root.find("schema")) {
    if (schema->type != JsonValue::Object ||
        !optionalString(schema->find("name"), out.provenance.schema_name) ||
        (schema->find("version") &&
         !integerValue(schema->find("version"), out.provenance.schema_version)))
      return {EventError::InvalidSchema, "Invalid schema", "schema"};
  }
  if (const auto* flags = root.find("flags")) {
    std::uint32_t value;
    if (!integerValue(flags, value)) return {EventError::InvalidFieldFormat, "Invalid flags", "flags"};
    out.flags = static_cast<EventFlags>(value);
  }
  if (const auto* correlation = root.find("correlation")) {
    if (correlation->type != JsonValue::Object)
      return {EventError::InvalidCorrelation, "Invalid correlation", "correlation"};
    if (const auto* field = correlation->find("correlation_id")) { if (!stringValue(field, text)) return {EventError::InvalidCorrelation, "Invalid correlation id"}; out.correlation.correlation_id = text; }
    if (const auto* field = correlation->find("parent_event_id")) {
      if (!stringValue(field, text)) return {EventError::InvalidCorrelation, "Invalid parent event id"};
      auto id = EventId::fromString(text);
      if (!id.isValid()) return {EventError::InvalidCorrelation, "Invalid parent event id"};
      out.correlation.parent_event_id = id;
    }
    if (const auto* field = correlation->find("activity_id")) { if (!stringValue(field, text)) return {EventError::InvalidCorrelation, "Invalid activity id"}; out.correlation.activity_id = text; }
    if (const auto* field = correlation->find("session_id")) { if (!stringValue(field, text)) return {EventError::InvalidCorrelation, "Invalid session id"}; out.correlation.session_id = text; }
    if (const auto* field = correlation->find("request_id")) { if (!stringValue(field, text)) return {EventError::InvalidCorrelation, "Invalid request id"}; out.correlation.request_id = text; }
  }
  auto error = parsePayload(root.find("payload"), out.payload);
  if (error.hasError()) return error;
  error = parseMetadata(root.find("metadata"), out.metadata);
  if (error.hasError()) return error;
  return {};
}

} // namespace

std::variant<Event, EventErrorDetail> EventDeserializer::deserialize(const std::string& json) {
  return deserialize(json.data(), json.size());
}

std::variant<Event, EventErrorDetail> EventDeserializer::deserialize(const char* data, std::size_t len) {
  if (!data || len == 0 || len > Event::kMaxPayloadSize)
    return EventErrorDetail(EventError::DeserializationFailed, "Empty or oversized input");
  JsonParser parser{data, len};
  JsonValue root;
  if (!parser.parseValue(root))
    return EventErrorDetail(EventError::DeserializationFailed, "Malformed JSON");
  parser.whitespace();
  if (parser.position != len)
    return EventErrorDetail(EventError::DeserializationFailed, "Trailing data after JSON value");
  Event event;
  EventErrorDetail error = parseEvent(root, event);
  if (error.hasError()) return error;
  return event;
}

} // namespace monix::events
