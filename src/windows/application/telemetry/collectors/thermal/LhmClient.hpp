#pragma once

#include "../../Snapshot.hpp"

namespace monix {

// Aplica al snapshot las temperaturas/ventiladores del helper Monix.Hw.exe
// (LibreHardwareMonitorLib). Si el helper no esta disponible o los datos estan
// caducados (>5s), no toca el snapshot y se mantiene el fallback WMI.
void LhmApply(Snapshot& snapshot);

// Detiene el helper y une su hilo de lectura. Llamar al cerrar la app.
void LhmShutdown();

}
