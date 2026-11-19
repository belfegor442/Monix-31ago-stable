# Naming and directory conventions

Monix has one repository-level source tree. Keep file names descriptive and make directory ownership explicit.

## Source files

- Use PascalCase.hpp and PascalCase.cpp for C++ modules.
- Keep resource names lower-case where the existing asset pipeline expects it: shaders, presets, fonts, images, logs, and generated data.
- Avoid date, phase, and temporary labels in durable source names.
- Keep compatibility wrappers only when a build target or external consumer still uses them.
- Do not introduce project source under runtime/.

## Directories

- src/core: platform-neutral core logic and contracts.
- src/windows/application: Windows application composition and its subsystems.
- src/windows/support: low-level Windows kernel and support contracts.
- src/windows/login: authentication and startup UI implementation.
- src/windows/sensors: native sensor and CPU assembly probes.
- src/windows/hardware: managed hardware helper source.
- tests/core and tests/windows: tests separated from production source.
- runtime: shaders, themes, fonts, borders, sounds, third-party runtime dependencies, tools, configuration, and generated output.
- docs: architecture and maintenance documentation.

## Dependency rules

- Platform-neutral code must not include Windows, Vulkan, GDI, or application UI headers.
- Windows-specific modules may consume src/core.
- The application composition layer may wire modules together; leaf modules should not include MonixApp.hpp merely to access unrelated services.
- Test runner implementation belongs under tests, not under production modules.
- Prefer explicit include roots and stable module headers over long relative paths that cross module boundaries.

## Generated files

Object files, executables, screenshots, shader caches, logs, exports, and ad-hoc test output belong under runtime/build, runtime/cache, runtime/logs, or runtime/exports. They should not sit at repository root.
