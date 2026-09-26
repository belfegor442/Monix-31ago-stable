#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace monix::universal {

enum class TransitionKind : std::uint8_t {
  Opened,
  Closed
};

const char* TransitionKindName(TransitionKind k);

struct Evidence {
  static constexpr std::size_t kMaxNotableSequences = 8;

  std::uint64_t first_sequence = 0;
  std::uint64_t last_sequence = 0;
  std::uint64_t observation_count = 0;
  std::uint64_t semantic_event_count = 0;
  std::vector<std::uint64_t> notable_sequences;
};

struct Representation {
  std::string condition_id;
  std::string subject;
  std::string situation;
  TransitionKind transition = TransitionKind::Opened;

  std::int64_t transition_time_ms = 0;
  std::int64_t observed_time_ms = 0;
  std::int64_t duration_ms = 0;

  bool has_value = false;
  double value = 0.0;
  double prev_value = 0.0;

  Evidence evidence;
};

struct EntityObservationAggregate {
  std::uint64_t count = 0;
  std::uint64_t first_sequence = 0;
  std::uint64_t last_sequence = 0;
  std::int64_t first_time_ms = 0;
  std::int64_t last_time_ms = 0;
};

struct ActiveCondition {
  std::string condition_id;
  std::string condition_key;
  std::string situation;
  std::string subject;

  std::uint64_t opened_sequence = 0;
  std::int64_t opened_time_ms = 0;
  std::int64_t opened_observed_ms = 0;

  std::uint64_t semantic_event_count = 0;
  Evidence evidence;
};

}  // namespace monix::universal
