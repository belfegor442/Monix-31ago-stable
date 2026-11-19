# Monix project structure

This document defines the canonical location for maintained source code, tests, runtime assets, and generated output.

## Canonical tree

    Monix/
    ├── src/
    │   ├── core/                         platform-neutral core
    │   └── windows/
    │       ├── application/              Windows application composition root
    │       │   ├── app/                  bootstrap, input, actions, lifecycle
    │       │   ├── core/                 Windows runtime helpers and typed snapshots
    │       │   ├── events/               application event integration
    │       │   ├── logging/              logging, history, export, notifications
    │       │   ├── renderer_vk/          Vulkan/OpenGL and shader runtime
    │       │   ├── scram/                risk engine and rules
    │       │   ├── settings/             settings model, registry, serialization
    │       │   ├── telemetry/            collectors, normalizer, state, pipeline
    │       │   ├── themes/               theme implementation code
    │       │   ├── ui/                   application UI and panels
    │       │   └── ...
    │       ├── hardware/                 managed hardware helper source
    │       ├── login/                    authentication and startup UI
    │       ├── sensors/                  low-level sensor probes
    │       └── support/
    │           ├── kernel/               kernel diagnostics and state contracts
    │           └── telemetry/            low-level telemetry contracts used by support
    ├── tests/
    │   ├── core/                         platform-neutral unit tests
    │   └── windows/
    │       ├── renderer_vk/              shader and Vulkan tests
    │       └── thirdparty/               doctest-based integration/regression tests
    ├── runtime/
    │   ├── build/                        generated executable and object files
    │   ├── Shaders/                      shader files and presets
    │   ├── themes/, fonts/, borders/     runtime visual assets
    │   ├── Sound/                        audio assets
    │   ├── third_party/                  vendored dependencies
    │   ├── libs/, tools/                 runtime libraries and build utilities
    │   ├── helper/                       helper runtime configuration
    │   ├── login/                        runtime-only login image assets
    │   ├── logs/, exports/, cache/       generated runtime data
    │   ├── build.ps1
    │   └── publish.ps1
    └── docs/

## Module responsibilities

### src/core

Contains shared models and logic that do not depend on Windows APIs or rendering. Platform adapters should translate OS-specific observations into these contracts rather than leaking platform types into the core.

### src/windows/application

Owns application startup, the Win32 message loop, telemetry orchestration, SCRAM, logging, settings, UI, themes, and graphics backends. It is the composition layer: it wires modules together but should not become a dumping ground for unrelated low-level platform code.

The application/core subtree is distinct from repository-level src/core: it contains Windows runtime helpers, anomaly detection, and typed snapshot adapters used by the application.

### src/windows/support

Contains low-level Windows kernel diagnostics and support contracts. It is separated from UI and application composition so that login and runtime diagnostics can share it without depending on the renderer.

### src/windows/login, sensors, and hardware

These directories contain maintained implementation source. They are not runtime asset folders. Their build inputs are declared explicitly in runtime/build.ps1.

### tests

Test code is outside production directories. Windows tests may include application interfaces and runtime assets, but production modules must not depend on test runner implementation headers during normal builds.

### runtime

Runtime assets are found relative to the executable. Do not put maintained C++ source here. Generated output belongs in runtime/build, runtime/cache, runtime/logs, and runtime/exports.

The runtime/login folder is reserved for the ami.png image used by the startup UI. The helper executable configuration remains in runtime/helper.

## Build entry point

runtime/build.ps1 resolves:

- $root to the runtime directory containing assets and generated output.
- $projectRoot to the repository root.
- Production source under src/windows.
- Shared core source under src/core.
- Tests under tests.

When adding, moving, or renaming source files, update the build unit list and include directories in the same change. Do not restore source files under runtime/src, runtime/login, or runtime/sensors.
