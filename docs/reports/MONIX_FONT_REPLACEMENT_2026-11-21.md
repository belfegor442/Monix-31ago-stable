# Monix font replacement — 21 November 2026

## Final selection

Selected family: **Ac437 SperryPC 8x16**.

The seven distinct candidate files supplied by the user were rendered with common specimens and compared with the provided Monix screenshot:

- Ac437 Acer710 Mono
- Ac437 Apricot XenC
- Ac437 HP 150 re.
- Ac437 NEC APC 3/8 × 16
- Ac437 Rainbow 100 re .132
- Ac437 Sperry PC 8 × 16
- AcPlus HP 150 re.

The NEC APC entry appeared twice in the supplied list, so seven unique candidate files were inspected.

The reference screenshot's red title glyph bounds measure 634 × 18 pixels. A common GDI specimen of the title string rendered at 20 px, bold, with aliased glyphs produced these bounds:

| Candidate | Glyph bounds |
|---|---:|
| Ac437 Acer710 Mono | 428 × 16 px |
| Ac437 Apricot XenC | 428 × 17 px |
| Ac437 HP 150 re. | 427 × 16 px |
| Ac437 NEC APC3 8x16 | 472 × 17 px |
| Ac437 Rainbow100 re.132 | 291 × 16 px |
| Ac437 SperryPC 8x16 | 474 × 18 px |
| AcPlus HP 150 re. | 427 × 16 px |

SperryPC 8x16 was selected because its glyph height matched the reference's 18-pixel title glyph height and its width was the closest among the supplied candidates. The TTF is redistributed unchanged.

The WPF presentation uses horizontal layout transforms by role rather than changing the font file or applying a global bold/stretch face:

| WPF role | Font size | Horizontal scale | Vertical scale |
|---|---:|---:|---:|
| General text | inherited | 1.29 | 1.00 |
| Panel headings | 18 px | 1.63 | 1.00 |
| Window title | 20 px | 1.38 | 1.00 |
| Monix brand wordmark | 34 px | 1.57 | 1.00 |
| Brand tagline | 13 px | 1.31 | 1.00 |

The font itself is set to normal stretch and uses aliased rendering. This keeps the glyph raster compact while compensating for the candidate font's narrower native proportions.

## Measured WPF comparison

The final WPF screenshot was captured at 2520 × 1350 physical pixels and normalized to the user's 1683 × 904 reference dimensions using nearest-neighbour sampling. The following measurements compare red/green glyph bounding rectangles, not every pixel in the complete interface.

| Region | Reference bounds | WPF bounds | Difference |
|---|---:|---:|---:|
| Window title | 634 × 18 px | 636 × 18 px | +2 px width, same height |
| Panel 01 heading | 266 × 14 px | 266 × 14 px | 0 × 0 px |
| Panel 02 heading | 152 × 14 px | 152 × 14 px | 0 × 0 px |
| Panel 03 heading | 181 × 20 px | 182 × 20 px | +1 px width |
| Panel 04 heading | 216 × 20 px | 218 × 20 px | +2 px width |
| MONIX brand | 115 × 26 px | 115 × 26 px | 0 × 0 px |

These measurements establish approximate glyph-region sizing only. They do not establish that individual glyph shapes, baselines, spacing, controls, charts, panel positions or the entire screenshot are pixel-identical. The WPF interface is not certified pixel-perfect and no zero-difference claim is made.

## Applied changes

- Removed both tracked copies of `Perfect DOS VGA 437 Win.ttf` from the repository's runtime and WPF asset folders.
- Removed active Perfect DOS VGA references from the CoreMonitor theme, Windows 98 theme, login diagnostics and login overlay.
- Replaced the interim Acer710 test asset with `Ac437_SperryPC_8x16.ttf` in the WPF resource package and native runtime font directory.
- Updated the Windows 98 theme manifest and the theme-manifest regression fixture to reference SperryPC.
- Updated the WPF font family and per-role horizontal text transforms. The supplied TTF file remains unchanged.
- Updated the native font build step to remove stale font files from `runtime/build/fonts/` before copying the current runtime font set.
- Added upstream attribution and the complete CC BY-SA 4.0 license text under `docs/licenses/`.

## Integrity and builds

The imported Windows font archive is version 2.2 of The Ultimate Oldschool PC Font Pack. Its MD5 was checked against the recorded import value:

`2e7738145d6328fcde6245efde7c23c8`

The SHA-256 of the selected TTF was checked across the maintained WPF source asset, native runtime asset and native build output; all three copies match.

Native C++ build:
- 20 stale compilation units rebuilt.
- Link succeeded.
- 0 compiler warnings.
- Optional post-link icon stamping was skipped because the optional `rcedit` utility is absent.

Native Quick QA:
- PASS: 968.
- FAIL: 0.
- SKIPPED: 74.
- BLOCKED: 0.
- ERROR: 0.

WPF:
- Published successfully in Release with .NET SDK 10.0.404.
- Self-contained Windows x64 package written to `runtime/build/wpf/Monix.exe`.
- LibreHardwareMonitor helper and legacy .NET Framework dependencies remain isolated in `runtime/build/wpf/hardware/`.
- The launched application responded normally and started the hardware helper as a child process.

## Remaining visual acceptance

Typeface choice and typography sizing are now measured against the reference, but this is not a completed whole-screen pixel-difference audit. The user's reported additional discrepancies still require region-by-region measurement and correction: panel rectangles, internal spacing, text baselines, chart geometry, scrollbars, buttons, borders, status text, clipping and the remaining extracted graphic assets.

No pixel-perfect or zero-discrepancy claim is made.
