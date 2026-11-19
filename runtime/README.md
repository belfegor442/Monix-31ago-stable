# Monix runtime

This directory contains runtime resources and build output. Maintained application source code lives in the repository-level src/ tree.

## Contents

- Shaders/: GLSL/Slang sources and shader presets loaded at runtime.
- themes/, fonts/, borders/: theme images, fonts, borders, and visual assets.
- Sound/: startup and notification audio.
- third_party/: vendored third-party headers and source dependencies needed by the native build.
- libs/, tools/: helper DLLs and build utilities.
- helper/: configuration for Monix.Hw.exe.
- login/: runtime-only startup image assets (ami.png).
- build/: generated executable, helper, object files, and build diagnostics.
- cache/, logs/, exports/: generated runtime data.

Do not add C++, C, assembly, or C# implementation source here. Put Windows implementation source under ../src/windows/.

## Build

Run from the repository root:

    powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\build.ps1

Output: runtime/build/Monix.exe and, when the helper dependencies are available, runtime/build/Monix.Hw.exe.

## Test modes

    & .\runtime\build\Monix.exe --test
    & .\runtime\build\Monix.exe --test-vulkan

build.ps1 discovers the repository root from its location and writes generated files into this runtime directory.
