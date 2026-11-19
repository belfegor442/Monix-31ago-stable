# Monix Native Architecture

> Source tree: production code is under src/core and src/windows/; Windows integration tests are under tests/windows. Runtime assets are under runtime/. See PROJECT_STRUCTURE.md for canonical ownership and dependency boundaries.

## Data Flow Pipeline

```
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚                        SENSOR PROVIDERS                             â”‚
â”‚  SnapshotPoller (CPU/RAM/GPU/Disk/Net/Thermal/Power/Process/...)   â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”¬â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
                               â”‚ raw Snapshot
                               â–¼
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚              PIPELINE ORCHESTRATOR (telemetry thread)               â”‚
â”‚  telemetry/PipelineOrchestrator.hpp â€” per snapshot:                 â”‚
â”‚  1. Normalizer.hpp       clamps/converts, emits NormalizeEvent log  â”‚
â”‚  2. Validator.hpp        bounds + suspicious/invalid detection      â”‚
â”‚  3. ScramEngine          29 RiskRules â†’ ScramResult                 â”‚
â”‚  4. CorrelationEngine    16 rules, EMA confidence, causal chains    â”‚
â”‚  5. StateStore           TimelineRing (64) + EntityTracker +        â”‚
â”‚                          ChangeSet (field-level change events)      â”‚
â”‚  6. TelemetryRelay       JSON broadcast (only if relay_enabled)     â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”¬â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
                               â”‚ snapshot + ScramResult + ChangeSet
                               â–¼
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚        SNAPSHOT CONSUMER (telemetry/snapshot/SnapshotConsumer.cpp)  â”‚
â”‚  - TelemetryBridge.OnChangeSet      â†’ EventBus (Process/Driver/...) â”‚
â”‚  - collector health transitions     â†’ EventBus (CollectorState)     â”‚
â”‚  - TelemetryBridge.OnScramFinding   â†’ EventBus (ScramFinding)       â”‚
â”‚  - PipelineOrchestrator.RecordScramEvent â†’ ScramHistoryRing + relay â”‚
â”‚  - AnomalyDetector block            â†’ EventBus (Anomaly)            â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”¬â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
                               â”‚ SystemEvent
                               â–¼
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚                      EVENT BUS (events/EventBus.hpp)                â”‚
â”‚  - MonixApp.SubscribeAll routes every SystemEvent to the UI log     â”‚
â”‚    (PushLog) with severity â†’ ColorRole mapping                      â”‚
â”‚  - Anomalies carry metadata "metric=... type=..."                   â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”¬â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
                               â”‚
                               â–¼
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚                         EXPORT + HISTORY                            â”‚
â”‚  TelemetryRelay (WebSocket port 8421) â€” OFF unless relay_enabled    â”‚
â”‚  - Broadcasts JSON snapshots + SCRAM updates to connected clients   â”‚
â”‚  - Zero-dependency RFC6455 implementation (SHA-1 + Base64)          â”‚
â”‚                                                                      â”‚
â”‚  ScramHistoryRing (128-event circular buffer)                        â”‚
â”‚  - timestamp, riskScore, headline, insight, diagnostics             â”‚
â”‚  - Query: GetRecent(), GetByRiskThreshold(), SerializeRecent()      â”‚
â”‚                                                                      â”‚
â”‚  HttpBridge (HTTP port 8422) â€” started with the relay                â”‚
â”‚  - GET /status   â†’ JSON pipeline status                             â”‚
â”‚  - GET /history  â†’ SCRAM event history (last 50)                    â”‚
â”‚  - CORS-enabled for browser clients                                 â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”¬â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
                               â”‚
                               â–¼
â”Œâ”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”
â”‚                       EXTERNAL CLIENTS                              â”‚
â”‚  - Web dashboard (WebSocket + HTTP)                                 â”‚
â”‚  - Python monitoring scripts                                        â”‚
â””â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”˜
```

## Component Inventory

### Telemetry core (Phases 0-11)
| File | Purpose |
|------|---------|
| `telemetry/Snapshot.hpp` | 413-line struct with ~400 telemetry fields |
| `telemetry/contract/EntityIdentity.hpp` | Entity identity (Process/Driver/Thread/Module) |
| `telemetry/contract/SensorState.hpp` | Sensor state contract types |
| `telemetry/state/*.hpp/.cpp` | StateStore, TimelineRing, EntityTracker, ChangeSet, UeoCorrelator |
| `telemetry/state/IChangeDetector.hpp` | Abstract change detection interface |
| `telemetry/state/ThresholdDetector.hpp/.cpp` | Numeric threshold detection |
| `telemetry/state/SnapshotChangeDetector.hpp/.cpp` | Multi-field delta comparison |
| `telemetry/state/ProcessChangeDetector.hpp` | Process lifecycle detection |
| `telemetry/normalization/Normalizer.hpp` | Clamps/converts raw telemetry to valid ranges |
| `telemetry/normalization/Validator.hpp` | Validates telemetry within bounds, reports issues |
| `telemetry/correlation/CorrelationEngine.hpp/.cpp` | 16-rule correlation with EMA confidence |
| `telemetry/correlation/CausalChain.hpp` | Cause-effect chain with lag detection |
| `scram/ScramEngine.hpp/.cpp` | Risk evaluation entry point (29 RiskRules) |
| `scram/risk/RiskScorer.hpp` | Budget-based risk scoring with diminishing returns |
| `scram/risk/SeverityTracker.hpp` | Hysteresis severity state machine |
| `scram/risk/HeadlineGenerator.hpp` | Formats SCRAM headlines with context |
| `scram/rules/*.hpp/.cpp` | 29 per-subsystem risk rules (CPU, GPU, thermal, net, ...) |

### Export + integration
| File | Purpose |
|------|---------|
| `telemetry/PipelineOrchestrator.hpp` | Wires Normalizerâ†’Validatorâ†’Scramâ†’Correlationâ†’StateStoreâ†’Relay |
| `telemetry/export/WebSocketServer.hpp` | RFC6455 WebSocket server (SHA-1, Base64, non-blocking) |
| `telemetry/export/TelemetryRelay.hpp` | JSON serialization + broadcast to WS clients |
| `telemetry/export/ScramHistoryRing.hpp` | 128-event SCRAM history ring buffer |
| `telemetry/export/HttpBridge.hpp` | HTTP status/history endpoint (CORS) |
| `telemetry/export/TelemetryExport.hpp` | Umbrella header |

### App-level wiring (added in the 2026-09 integration)
| File | Purpose |
|------|---------|
| `events/EventBus.hpp`, `events/SystemEvent.hpp` | In-process event bus + typed SystemEvent |
| `telemetry/TelemetryBridge.hpp` | ChangeSet/health/SCRAM â†’ SystemEvent conversion |
| `core/anomaly/AnomalyDetector.hpp` | Rolling-baseline anomaly detection (Ïƒ-deviation, patterns, process bursts) |
| `core/snapshot/SnapshotAdapter.hpp` | Legacy `Snapshot` â†’ `SystemSnapshot` mapping |
| `core/snapshot/*State.hpp` | Per-subsystem typed state (CPU, GPU, Thermal, Network, ...) |
| `MonixApp.hpp/.cpp` | Owns EventBus, TelemetryBridge, PipelineOrchestrator, AnomalyDetector; subscribes bus â†’ UI log |

### Settings
| Key | Type | Default | Purpose |
|-----|------|---------|---------|
| `relay_enabled` (monix.ini) | bool | `false` | Starts WS 8421 + HTTP 8422 relay at app startup |

### Tests
| File | Purpose |
|------|---------|
| `tests/**` (repo root) | Core test suite â€” run with `Monix.exe --test` (17 tests) |
| `tests/windows/renderer_vk/test_pipeline.cpp` | Preset parse/graph/compiler pipeline tests |
| `tests/windows/renderer_vk/test_runtime.cpp` | Vulkan runtime + shader compile tests (19/21; 2 need slangc.exe) |

## Anomaly Detection

Runs inside the telemetry thread after `PipelineOrchestrator::ProcessSnapshot()`:

1. `SnapshotAdapter::FromLegacy(snapshot)` builds a typed `SystemSnapshot`.
2. `AnomalyDetector::RecordSnapshot` keeps a 200-sample window; `RecordBaseline`
   feeds running mean/variance (capped at 1000 samples) for 10 metrics:
   `cpu.pct`, `memory.usedPct`, `gpu.pct`, `gpu.tempC`, `thermal.cpuCoreTempC`,
   `network.latencyMs`, `network.pingRttMs`, `storage.read/writeBytesPerSec`,
   `processes.count`.
3. `Detect()` produces:
   - **Ïƒ-deviation**: |value âˆ’ mean| > 3Ïƒ (severity High; Critical above 4Ïƒ)
   - **patterns**: monotonic CPU rise over 5 samples; CPU temp rising above 70 Â°C
   - **process bursts**: per-PID CPU > 2Ã— its own 3-sample average and > 30 %
4. Results are deduplicated per `metric|type|pid` key with a 5 s cooldown
   (`lastAnomalyNs_`, cleared above 256 entries) and emitted as
   `SystemEvent{type=L"Anomaly", category=Diagnostic, subsystem=L"anomaly",
   metadata="metric=... type=..."}` on the EventBus.
5. `MonixApp::SubscribeAll` logs every bus event to the UI log with
   severity â†’ ColorRole mapping.

## Relay (external API)

The relay is **disabled by default**. Enable it in `monix.ini`:

```ini
relay_enabled=true
```

On startup `MonixApp::Run()` reads the flag under `configMutex_` and, if set,
calls `pipeline_.InitializeRelay(WsConfig{8421})` + `StartRelay()` (HTTP
bridge binds port +1 = 8422) and logs `RELAY SUCCESS/ERROR`. The relay stops
in the destructor right after `StopTelemetry()`. Changing the flag requires
a restart (no hot toggle on config reload).

### Dashboard Connection Guide

#### WebSocket (port 8421)

```javascript
const ws = new WebSocket('ws://localhost:8421');
ws.onmessage = (e) => {
  const data = JSON.parse(e.data);
  if (data.type === 'snapshot') {
    updateDashboard(data.cpu, data.ram, data.gpu, data.scram);
  } else if (data.type === 'scram') {
    updateScramPanel(data.risk, data.headline, data.diagnostics);
  }
};
```

#### HTTP API (port 8422)

```bash
curl http://localhost:8422/status   # pipeline status JSON
curl http://localhost:8422/history  # last 50 SCRAM events
```

#### JSON Message Types

**snapshot** (streamed every telemetry tick):
```json
{
  "type": "snapshot",
  "ts": 1234567890,
  "sample": 42,
  "cpu": {"pct": 67.3, "cores": 16, "freqMhz": 3600, "tempC": 72.1, "thermalThrottle": false},
  "ram": {"pct": 54.2, "usedMb": 8672, "totalMb": 16384, "availMb": 7712},
  "gpu": {"pct": 23.1, "tempC": 58.0, "vramUsedMb": 2048, "vramTotalMb": 12288},
  "disk": {"readMb": 45.2, "writeMb": 12.8, "queueLen": 0.3, "pctUsed": 62.1},
  "net": {"upMb": 1.2, "downMb": 8.4},
  "power": {"batteryPct": 87, "batteryLife": 85},
  "uptime": {"ms": 345600000},
  "processes": {"count": 284},
  "security": {"unsignedDrivers": 0, "debugPort": 0},
  "scram": {"risk": 25, "headline": "...", "insight": "...", "diagnostics": []}
}
```

**scram** (emitted on severity change or periodic update):
```json
{
  "type": "scram",
  "ts": 1234567890,
  "risk": 65,
  "headline": "CPU pressure sustained above threshold",
  "insight": "CPU usage has been above 80% for 30+ seconds with elevated context switches.",
  "diagnostics": ["cpu=87% contextSwitches=45000 thermal=78C"]
}
```

**status** (broadcast on demand):
```json
{
  "type": "status",
  "message": "Pipeline running: 1247 samples, 0 errors, 2 WS clients"
}
```

## SnapshotConsumer Integration (as implemented)

`telemetry/snapshot/SnapshotConsumer.cpp`, per snapshot on the telemetry thread:

```cpp
// 1. Normalize + validate + SCRAM + correlation + state + broadcast
const auto pipelineResult = pipeline_.ProcessSnapshot(snapshot,
    hadPrevious ? &previous : nullptr, scramEngine_, scramResult_,
    timestampNs / 1000000ULL, sampleIndex);

// 2. StateStore change events â†’ EventBus (via TelemetryBridge.OnChangeSet)
// 3. Collector health transitions â†’ EventBus (state machine per source)
// 4. SCRAM finding â†’ EventBus (OnScramFinding) + UI log severity mapping
// 5. History + relay update (A3)
pipeline_.RecordScramEvent(scramResult_, monotonicNs / 1000000ULL);

// 6. Anomaly detection (B): adapter â†’ baselines â†’ Detect â†’ dedupe â†’ EventBus
```

Threading: `pipeline_` and `anomalyDetector_` are only touched by the
telemetry thread. `lastAnomalyNs_` (dedupe map) is likewise telemetry-thread
only. `eventBus_` is the fan-out point consumed by the UI thread via
`SubscribeAll`.

## Pruned Modules (2026-09)

Removed as dead code (not referenced by any consumer in the build):

- `src/windows/application/debug/`, `src/windows/application/storage/`, `src/windows/application/analysis/`
- `core/{MonixCore,Timeline,TimelineBridge,SessionManager,Exporter,ActionExecutor,CollectorBridge}.hpp`
- `core/{scram,correlation,diagnostics,history}/`
- `events/EventGenerator.hpp`
- `telemetry/{EnvironmentCollector,EnvironmentBaseline,ChangeDetector,ModuleDetector,PipelineHealth}.*`
- `telemetry/etw/`, `telemetry/collector/`
- `telemetry/contract/{Measurement,SensorProvider,TemporalModel}.hpp`

## Future Work

- **Diagnostics report**: aggregated SCRAM + anomaly report export (PDF/JSON)
- **History UI**: screen over `ScramHistoryRing` + anomaly log persistence
- **Sessions/storage**: snapshot persistence and session resume
- **ETW collector**: kernel event ingestion (`telemetry/etw/` was pruned; re-add under a consumer)
- **Environment inventory**: baseline of hardware/software changes over time
- **EventGenerator**: synthetic events for demo mode
- **ScramEngine2**: next-gen risk evaluation (v1: 29 rules, budget scoring)
- **core/correlation**: app-level correlation UI/model
- **ui/screens**: additional dashboard screens
- **GpuValidator**: GPU-specific validation layer

## Windows CRT/TLS startup constraints

The Windows executable must reach `wWinMain` before initializing services that
depend on the process heap, iostreams, or system entropy. Non-trivial
namespace-scope `thread_local` objects can be initialized by the CRT TLS
callback before `wWinMain`; do not seed random generators or construct
iostream-backed objects in that phase.

- `events::EventId::generate()` owns a function-local, process-wide
  `std::mt19937_64` initialized on first use. A mutex protects the shared
  generator; four random words are drawn under one lock. This avoids invoking
  `std::random_device` from a TLS initializer.
- The doctest runner defines `DOCTEST_CONFIG_NO_MULTITHREADING` because Monix
  executes doctest cases serially and its doctest test translation units do not
  use worker threads. This keeps doctest's stream/context storage out of
  pre-entry TLS initialization. Keep this constraint aligned with the test
  execution model; if tests are parallelized, revisit the storage strategy
  rather than simply removing the configuration.

The startup regression was traced through the CRT TLS callback: the original
EventId RNG reached `std::random_device` / `rand_s`; after deferring that
generator, doctest's `g_oss` stream initializer became the next failing TLS
initializer. Both issues were addressed without editing the vendored
`runtime/third_party/doctest/doctest.h`.

## CLI argument consumption

`app/bootstrap/CliParser.cpp` uses mutually exclusive option dispatch. When
an option consumes a following token (for example `--reference`,
`--retroarch-snapshot`, or `--presets-dir`), that token is treated only as
the option value and is not re-evaluated as a separate switch. The optional
`--visual-reference` path remains accepted only when the next token does not
begin with `-`.
