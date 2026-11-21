# Monix WPF UI migration

**Status:** Phase 1 — WPF visual shell built, runnable, and refined against the 1648 × 911 reference; pixel-level acceptance remains open
**Target:** .NET 10 LTS, WPF, XAML, Windows x64

## Decision

The new desktop presentation layer is being moved from the hand-built C++/Win32/GDI/OpenGL/Vulkan UI to C# and Windows Presentation Foundation (WPF).

WPF now owns the new window, layout, control templates, styles, typography, binding, and visual composition. XAML is the declarative source for the dashboard rather than an additional wrapper around the old renderer.

The existing native executable and C++ modules are retained during the transition. They have not been deleted or silently represented as migrated. The native application still contains telemetry, logging, settings, diagnostics, updater, SCRAM and other services coupled to `MonixApp`.

## Phase 1 delivered

The first WPF application lives at:

`src/windows/desktop/Monix.Desktop/`

It currently contains:

- .NET 10 Windows Desktop project targeting `net10.0-windows`.
- WPF `App.xaml` and dashboard window.
- Separate XAML theme dictionary with the CRT palette and reusable controls.
- Packaged copy of the repository's existing Perfect DOS VGA 437 font.
- Eight-panel dashboard arranged as a four-column, two-row composition.
- WPF data binding and view-model collections for process, log and Windows-event rows.
- Window chrome, resize, minimize, maximize and close behaviour.
- Working in-session demo log filtering, search visibility, clear, pause-state toggle, and text exports.
- Demo charts and sample data, visually labelled as sample data and not presented as live measurements.
- Reference-sized 1648 × 911 window composition, with the eight-panel geometry, title strip, panel dividers, progress bars, tables, charts and settings layout refined against the supplied screenshot.
- Incorporated the pixel-style Monix mark and Perfect DOS VGA 437 font into the WPF asset pipeline; added a subtle scanline layer and adjusted text scale, spacing and control density.
- Removed the extra WPF status footer because it is not present in the reference composition.

The latest local visual review is saved as `runtime/build/monix-wpf-final-reference.png` (generated output; not a source asset). The screenshot is a close structural and typographic match, not yet certified pixel-identical. The original reference image still needs to be available as a local comparison source for automated overlay/difference measurement.

## Build and launch

Build/publish the Windows x64 standalone beta:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\build-desktop.ps1
```

The self-contained package is written to:

`runtime/build/wpf/Monix.exe`

This publish includes the .NET runtime and WPF framework required by the app. It does not require the target user to install .NET separately.

For a regular development build:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\build-desktop.ps1 -NoPublish -Configuration Debug
```

The build script selects the per-user .NET installation when available and verifies that the selected SDK is version 10 before building.

## Migration boundary

Phase 1 is a new WPF frontend, not yet the complete removal of the old C++ user interface.

The following remain native and are not yet consumed by the WPF frontend:

- C++ telemetry orchestration and sensor collection.
- Existing native log manager and persistent history.
- Existing settings registry and configuration migration.
- Windows Event Log collection pipeline.
- SCRAM diagnostics and risk engine.
- Native update and startup flows.
- Hardware sensor helper integration.

The WPF view-model currently uses explicitly identified sample values. No sample data should be described as a real hardware reading or Windows event.

## Next engineering phases

1. Establish stable, versioned service contracts for telemetry, logs, events, settings and diagnostics.
2. Expose the existing C++ services to the WPF process through a narrow adapter boundary. Prefer an out-of-process bridge for isolation while interfaces are still changing; avoid importing the Win32 windowing or rendering subsystem into WPF.
3. Bind real telemetry snapshots to WPF view-models and remove sample values one feed at a time.
4. Port remaining presentation-only actions and settings to C# where this simplifies the product.
5. Retire the old Win32 message loop, hit-testing, input handlers, GDI renderer, custom font manager and Vulkan/OpenGL UI paths once no longer used.
6. Keep core tests and backend validation independent of the WPF visual layer.

## Visual fidelity rules

When recreating a supplied reference, treat it as a measured design source:

- Work from its actual dimensions and aspect ratio.
- Measure panel rectangles, line weights, spacing, typography, baselines and alignment.
- Extract usable logos, symbols, textures and other visible resources from the source.
- Prefer the bundled bitmap-like font where it matches the reference; test font rendering at the target pixel size and DPI.
- Do not invent substitute assets when an element is visible in the reference.
- Record inferred or unrecoverable glyphs instead of pretending they were extracted.
- Compare screenshots at the same logical size and DPI using overlays and image differences.
- Treat contrast, luminance, color temperature and visual density as part of the design, not decorative afterthoughts.

The reference's proportions are a starting design target, not a claim of pixel-perfect completion. Final acceptance requires same-resolution screenshot comparison.
