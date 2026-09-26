#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace monix::universal {

// Variable de estado nominal de una entidad (p.ej. load=NORMAL|HIGH_LOAD).
// Persistente hasta la siguiente transicion; previous conserva el valor anterior.
struct StateVariable {
  std::string variable;
  std::string current;
  std::string previous;
  std::int64_t since_ms = 0;
  std::uint64_t sequence = 0;
};

// Estado de una entidad: sus variables de estado y las condiciones activas.
struct EntityState {
  std::string entity_id;
  std::map<std::string, StateVariable> variables;
  std::vector<std::string> active_conditions;  // condition keys, orden de apertura
};

// Transicion de estado registrada (trazabilidad; anillo acotado).
struct StateTransition {
  std::string entity_id;
  std::string variable;
  std::string from;
  std::string to;
  std::int64_t occurrence_ms = 0;
  std::int64_t observed_ms = 0;
  std::uint64_t sequence = 0;
};

}  // namespace monix::universal
