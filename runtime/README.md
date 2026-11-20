# Monix runtime

This directory contains runtime resources, build scripts, and generated output. Maintained application source code lives in the repository-level `src/` tree.

## Contents

- `Shaders/`: GLSL/Slang sources and shader presets used by the legacy renderer.
- `themes/`, `fonts/`, `borders/`: shared visual assets.
- `Sound/`: existing startup and notification audio.
- `third_party/`: vendored dependencies required by the native build.
- `libs/`, `tools/`: helper DLLs and build utilities.
- `helper/`: configuration for the legacy hardware helper.
- `login/`: legacy startup image assets.
- `build/`: generated native and WPF build output.
- `cache/`, `logs/`, `exports/`: generated runtime data.

Do not add maintained C++, C, assembly, or C# implementation source here. Put Windows implementation source under `../src/windows/`.

## Primary desktop beta: WPF

Build the new C# / WPF / XAML desktop beta using the .NET 10 SDK:

    powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\build-desktop.ps1

Output: `runtime/build/wpf/Monix.exe` and its self-contained Windows x64 runtime package.

The package includes the .NET runtime and WPF framework, so users do not need to install .NET separately.

For a normal development build:

    powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\build-desktop.ps1 -NoPublish -Configuration Debug

## Legacy native build and regression testing

The previous C++/Win32 executable is retained temporarily for backend and regression testing:

    powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\build.ps1

Output: `runtime/build/Monix.exe` and, when helper dependencies are available, `runtime/build/Monix.Hw.exe`.

Existing native test modes:

    & .\runtime\build\Monix.exe --test
    & .\runtime\build\Monix.exe --test-vulkan

Do not treat the legacy native executable as the new WPF visual beta. The two outputs are deliberately kept in separate paths until the C++ services have been decoupled from the old windowing and renderer code.
