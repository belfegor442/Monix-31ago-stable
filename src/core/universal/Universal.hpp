#pragma once

#include "Representation.hpp"
#include "State.hpp"
#include "events/Event.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace monix::universal {

// Resultado de ingesta en Universal.
enum class SubmitResult {
  Accepted,    // registrado / transicion efectuada
  Invalid,     // viola el contrato de observacion o evento semantico
  Suppressed,  // apertura repetida de una condicion ya activa (sin nueva representacion)
  Ignored      // cierre sin condicion activa (invariante: Closed implica Active)
};

const char* SubmitResultName(SubmitResult r);

// Contrato de ingesta (esquema inspirado en OpenTelemetry):
//
// Observacion cruda (colector -> Universal, via observe()):
//   - events::Event con isRaw() == true
//   - type: cualquiera (ej. "monix.cpu.load")
//   - entity: obligatorio (EntityRef valido)
//   - time.occurrence = event_time (cuando ocurrio)
//   - time.ingestion  = observed_time (cuando se observo)
//   - payload opcional: "value", "prev_value"
//
// Evento semantico (analizador -> Universal, via emitEvent()):
//   - events::Event con flag Derived (EventFlags::Derived)
//   - entity: obligatorio (sujeto de la condicion)
//   - action.name: "opened" | "cleared" (transicion de condicion)
//                | "state_changed" (solo transicion de variable de estado)
//   - time.occurrence = event_time; time.ingestion = observed_time
//   - payload "condition" (opcional): identificador de la condicion que abre/
//     cierra (p.ej. "CPU_LOAD"), independiente del nombre del evento (p.ej.
//     CPU_HIGH_START / CPU_HIGH_END). Si falta, se usa type.qualifiedName().
//   - payload "state_var" + "state" (opcionales en opened/cleared, obligatorios
//     en state_changed): upsert de la variable de estado de la entidad
//     (p.ej. state_var="load", state="HIGH"). Mismo valor => sin transicion.
//   - payload "value", "prev_value" (opcionales): valores para la representacion.
//
// Solo las transiciones de condicion (opened/cleared) generan representaciones;
// las de estado actualizan el modelo y quedan en el historial de transiciones.
//
// Representacion (Universal -> consumidores, via onRepresentation()):
//   - Structured Representation (transition Opened/Closed, subject, situation,
//     transition_time_ms = event_time, observed_time_ms = observed_time,
//     duration_ms solo en Closed, Evidence con primera/ultima secuencia y conteos).
//   - Universal no formatea texto ni hace I/O: el consumidor decide render/log.
//
// Garantias: ingestas O(1) con un unico mutex; emision de representaciones
// sincrona al llamador, fuera de la seccion critica (los handlers no deben bloquear).
class Universal {
public:
  using RepresentationHandler = std::function<void(const Representation&)>;

  static constexpr std::size_t kMaxHistory = 4096;
  static constexpr std::size_t kMaxStateHistory = 4096;

  // Ingesta de observacion cruda: actualiza agregados por sujeto y historial
  // acotado. Nunca genera representaciones. Devuelve Invalid si viola contrato.
  SubmitResult observe(const events::Event& observation);

  // API de analizadores: emite un evento semantico. Abre o cierra la condicion
  // (type + entity); una apertura repetida con condicion activa devuelve
  // Suppressed sin emitir representacion; un cierre sin condicion activa
  // devuelve Ignored. Cada transicion efectiva genera una Representation.
  SubmitResult emitEvent(const events::Event& semantic_event);

  // Suscripcion de consumidores de representaciones. Multiples handlers;
  // se invocan sincronamente en el mismo hilo que emitEvent, fuera del lock.
  void onRepresentation(RepresentationHandler handler);

  std::size_t activeConditionCount() const;
  std::optional<ActiveCondition> activeCondition(const std::string& condition_key) const;
  std::size_t historySize() const;
  std::optional<EntityObservationAggregate> observationAggregate(const std::string& entity_id) const;

  // Estado por entidad: variables de estado + condiciones activas (ord. apertura).
  std::optional<EntityState> entityState(const std::string& entity_id) const;
  std::vector<std::string> activeConditionKeys(const std::string& entity_id) const;
  std::size_t stateHistorySize() const;

  // Limpia estado (condiciones, estados, agregados, historiales, contador de ids);
  // conserva los suscriptores registrados.
  void reset();

  static std::string makeConditionKey(const events::EventType& type, const events::EntityRef& entity);

  // Tipo de condicion efectivo de un evento semantico: payload "condition"
  // si existe, si no type.qualifiedName().
  static std::string conditionTypeOf(const events::Event& semantic_event);

private:
  struct HistoryEntry {
    std::uint64_t sequence = 0;
    std::int64_t occurrence = 0;
    std::int64_t ingestion = 0;
    std::string entity_id;
    std::string type_qualified;
  };

  void applyStateTransition(const events::Event& semantic_event, const std::string& entity_id);

  mutable std::mutex mutex_;
  std::unordered_map<std::string, ActiveCondition> conditions_;
  std::unordered_map<std::string, EntityObservationAggregate> aggregates_;
  std::unordered_map<std::string, EntityState> entity_states_;
  std::deque<HistoryEntry> history_;
  std::deque<StateTransition> state_history_;
  std::vector<RepresentationHandler> handlers_;
  std::uint64_t next_condition_id_ = 1;
};

}  // namespace monix::universal
