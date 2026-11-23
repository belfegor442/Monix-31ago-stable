# Monix CRT terminal refinement - 22 November 2026

## Objective

The previous interface still read as a modern dashboard with retro styling. This pass removes the remaining modern-looking controls and reshapes the Overview into a four-signal terminal instrument display.

## CRT rendering and typography

- Default typeface: embedded Ac437 SperryPC 8x16. F9 and the font manager retain all eight available terminal faces.
- Removed horizontal font scaling and heavy default bolding so characters retain their native bitmap proportions.
- Added a visible horizontal CRT scan raster and a subtle vertical aperture mask. The screen edges darken naturally; the bright decorative outer frame and synthetic glass reflection are removed.
- Kept a single green phosphor palette. Severity is expressed through INFO/WARN/ERROR/CRIT labels and phosphor intensity, not modern red/blue/yellow colour coding.
- Removed the standard Windows resize grip. Window controls use terminal-style ASCII glyphs.
- Replaced the default WPF ComboBox template with a dark terminal selector, pixel-font items and a green selection state. Text boxes, buttons and progress bars use the same terminal chrome.

## Overview instrument panel

- Restored the SYSTEM OVERVIEW heading and four compact live instruments: CPU, MEMORY, GPU and NETWORK.
- CPU, GPU and network use small live signal traces. Memory is shown with a segmented phosphor bar.
- Replaced three separate modern graph cards with one shared 60-second scope showing CPU, GPU, RAM and VRAM over the same 0-100% scale.
- Added the five-step vertical scale, -60s through NOW time marks and a four-signal legend. Each trace uses a terminal line pattern so signals remain distinguishable in monochrome.
- The four plotted histories are sourced from live telemetry; RAM and VRAM are normalized to percentages before plotting.
- The right event rail uses one-line timestamp/severity/provider/message rows. System Status presents live subsystem readings.

## Live functionality

All visible readings, process rows, event rows, and session-log entries remain bound to live services. The Process Explorer still supports its expanded inventory, sorting, searching, metadata and guarded process actions. The Log page retains search, filtering and export.

No static screenshot is used as the application UI. No process termination or other destructive operation was performed during this work.

## Validation

- WPF Release build: 0 warnings, 0 errors.
- WPF smoke tests: 15 PASS, 0 FAIL, 0 SKIP.
- Hardware provider: online; 135 valid sensor readings.
- Published app launched from runtime/build/wpf/Monix.exe; helper confirmed online.
- Full-window capture inspected at 1536 x 1024.
- UI Automation opened Process Explorer and Log. The terminal sort selector expanded and changed sorting to NAME; the first rows were alphabetically ordered. Sorting was reset to CPU and the app was returned to Overview.
- Published process remained running on the desktop.

## Fidelity boundary

This pass restores a recognizably 1980s monochrome CRT terminal presentation instead of applying retro colours to modern WPF controls. It has not been certified pixel-identical to the source bitmap; a full pixel-difference audit of every glyph, boundary, measurement and extracted asset remains outstanding.
## 22 November 2026 - cross-page alignment repair

The previous pass left inconsistent default PanelFrame margins on several pages. This caused the Overview to begin at the workspace edge while Process Explorer, its detail pane, Log and Windows Events began roughly six physical pixels further in. The page toolbars and table borders therefore did not share the same left and right guides.

This repair normalizes the primary content edges and the components that must meet them:

- Overview: aligned the four metric-card bounds, panel heading, performance graph, process area and lower session console to the shared center workspace.
- Navigation: moved the menu heading, arrow rows, selected inverse-video strip, Core and System Info contents to their reference insets. Matched the selected row's vertical pitch to the source.
- Process Explorer: removed the extra default panel inset from the inventory and selected-process detail surfaces, so both now share the same workspace edges.
- Log and Windows Events: aligned each table and detail surface with its action toolbar instead of leaving a separate default border margin.
- Right rail: synchronized the event, system-status and disk panels to a common left/right guide and tightened their vertical gaps.
- Hardware: inspected the four equal-width hardware cards and live sensor map after the alignment changes.
- Overview instruments: centered headings and primary figures; CPU and GPU micro-graphs now use discrete terminal bars.

The latest full-window captures were inspected at 1536 x 1024 on Overview, Process Explorer, Log, Windows Events, Settings and Hardware. Process Explorer showed 212 live processes; the sensor inventory continued to report 135 valid readings. The application was returned to Overview after inspection.

## Latest validation

- WPF Release build after the final alignment changes: 0 warnings, 0 errors.
- WPF smoke suite after the final alignment changes: 15 PASS, 0 FAIL, 0 SKIP.
- Standalone publish completed successfully to runtime/build/wpf/Monix.exe.
- Published application launched and remained running on the desktop.

The screenshots confirm the main page guides are now consistent across the audited screens. They do not establish exact pixel identity with the 1986-style reference; that still requires a formal same-resolution image-difference audit.
## 22 November 2026 - dense 80s terminal dashboard pass

The user's 2047 x 1093 capture exposed a different failure mode: the shell gave almost all width to the center workspace, the Overview recycled the full process inventory as a tall list, and the right-hand GPU/RAM display left large uninstrumented areas. This pass changes the underlying layout and data feeds rather than adding decorative CRT effects.

### Geometry and content density

- Replaced fixed 164-DIP / 296-DIP side columns with a responsive 0.95 : 3.1 : 1.65 three-column console, with explicit minimum widths. Left navigation, Core, System Info and pixel-mark panels stretch with their rail.
- Replaced the Overview's full process inventory binding with an independent ranked Top 64 live process feed. It retains PID, image name, CPU, working set and state; the full Process Explorer remains separate and still exposes up to 512 processes.
- Reduced the Overview row pitch to a compact 8x16 terminal rhythm. Added a live inventory/working-set footer and a working VIEW ALL command to Process Explorer.
- Replaced the two sparsely populated GPU/memory summary blocks with four live oscilloscope instruments: GPU thermal/load, VRAM allocation, physical memory and disk transfer. Each graph stretches to the instrument cell rather than being fixed to a thin 22-DIP strip.
- The right event rail now has its own latest-24 event feed and a VIEW ALL command to Windows Events. The full Events page is not truncated by this home-screen limit.
- Rebalanced the right rail toward System Status and made the status panel a two-column terminal readout. It now surfaces CPU, memory, GPU, storage, latency, hardware provider, process count, sensor count, network totals, CPU clock, GPU temperature/clock, disk I/O and processor-thread count.
- The whole interface remains monochrome green, using the embedded Sperry PC 8x16 bitmap face, discrete terminal controls, scanline/aperture overlays and live signal plots. No static image was substituted for a functional panel.

### Live validation on BELFEGOR442-PC

- Final full-window capture inspected at 1536 x 1024. It shows responsive side rails, four live resource traces, a compact ranked process console, a denser two-column status readout, event stream and the session log.
- UI Automation verified exactly 64 process-row controls on the Overview, plus both VIEW ALL commands. Process Explorer opened from its VIEW ALL command; Windows Events opened from the event-stream VIEW ALL command; the app was returned to Overview.
- Live Process Explorer inventory: 165 processes at the last capture. Hardware provider: 135 valid sensor readings.
- WPF Release build: 0 warnings, 0 errors.
- WPF smoke suite: 15 PASS, 0 FAIL, 0 SKIP.
- Standalone publish succeeded to runtime/build/wpf/Monix.exe, and the published app was relaunched and left open on Overview.

The result is substantially denser and more faithful to the requested terminal composition. It has not been certified as pixel-identical to the reference bitmap; a formal per-pixel geometry and glyph audit is still outstanding.
## 23 November 2026 - final original-bitmap skin and live-data overlay

The earlier WPF recreation using extra glow, rolling refresh beams, artificial startup/flicker effects and a rounded bezel was rejected. Those additions made the interface look synthetic. They have been removed from the active Overview.

### Source image and composition

- The final Overview uses the original 1536 x 1024 source bitmap directly: Assets/Reference/Monix-CRT-Reference.png.
- This preserves the source's original pixel geometry, CRT curvature, scan raster, border lines, aperture pattern, phosphor treatment, title strip, logo and panel frames. No recreated border, scanline texture, generic gradient or artificial glow is layered over it.
- The original extracted Selected Navigation Row bitmap is used as-is. The remaining navigation labels are mapped to actual WPF pages and use transparent clickable hit targets.
- Dynamic regions are masked only where the 1986 sample contains stale values. Current telemetry and current Windows events/logs are painted over those regions in the embedded Ac437 SperryPC 8x16 face.
- The old shell remains available for Hardware, Tasks, Usage, Logs, Events, Network and Settings; returning to Overview loads the bitmap skin again.

### Live regions

- Four top instruments: CPU, memory, GPU and network. The small CPU/GPU charts use live histories; the memory meter and upload/download rates use real readings.
- 60-second multi-series scope draws CPU, GPU, RAM and VRAM histories on the original plot region.
- The ranked process table shows five real processes. Per-process GPU values are N/D because the current collector has no valid per-process GPU measurement; the complete Process Explorer remains available.
- The small secondary panel is labelled GPU / THERMAL and displays actual temperature/load history instead of pretending Monix measures frame-time.
- The memory panel displays used/total memory and percentage.
- The right event stream uses recent Windows events with category tags derived from event provider/message text. System Status uses current threshold-aware CPU, RAM, GPU, storage, network and thermal values.
- Disk Usage shows the detected C: volume only. The log surface uses live Monix records. The footer uses current event, alert, error, uptime and sensor-provider state.
- Graphs move only when their bound telemetry histories update. There is no fake all-screen sweep, idle flicker or boot animation in the Overview.

### Validation

- Release WPF build: **0 warnings, 0 errors**.
- WPF smoke tests: **15 PASS, 0 FAIL, 0 SKIP**.
- Hardware provider: **135 valid sensor readings**.
- Published binary rebuilt at runtime/build/wpf/Monix.exe and launched on the interactive desktop.
- UI Automation found the eight navigation targets and both VIEW ALL targets, navigated to Hardware and returned to the bitmap Overview.
- Final live capture inspected at **1536 x 1024**. The source composition is retained; no pixel-perfect claim is made because live-data masks and labels intentionally differ from the static source.

## 23 November 2026 - CRT mask texture and phosphor alignment

- Replaced all 18 flat #000200 content masks in ReferenceOverview with an ImageBrush tiled from a verified blank 24 x 32 pixel region of the original reference bitmap (x=176, y=336). The masks retain the original image's dark-green phosphor texture and raster instead of producing smooth black rectangles.
- Added a restrained 1.65-DIP phosphor halo to live overlay text and normalized the overlay's pale/soft greens to the source's main monochrome green (#43F43A).
- Set explicit source-green text on the live event rows and the session log so those data surfaces no longer render in a different pale/white tone.
- Extended the left Core/System Info masks to cover the final stale pixels and added a 2 x 14 pixel texture patch for the remaining two-pixel remnant at the right end of the GPU-name row. The underlying panel guide remains visible.
- Inspected a fresh 1536 x 1024 published-app capture: the flat black rectangles are gone and the former right-edge text remnant is no longer visible.
- Release build: 0 warnings, 0 errors. WPF smoke suite: 15 PASS, 0 FAIL, 0 SKIP. Hardware provider: 135 valid readings. Published app relaunched and left on Overview.

## 23 November 2026 - shared CRT visual system across all WPF pages

The original-bitmap treatment remains the Overview landing page. The remaining seven pages now use the same reusable CRT surface and text-rendering resources rather than falling back to the older flat, bright WPF styling.

### Shared visual system
- The MainWindow background and every panel frame use the extracted 24 x 24 pixel dark phosphor texture (Assets/Extracted/Reference/CRT-blank-tile.png).
- The global TextBlock style uses the embedded Ac437 SperryPC 8x16 face, display-mode aliased rasterization, monochrome #43F43A phosphor and a repeating 3-pixel horizontal phosphor mask.
- Panel titles use the same phosphor and raster settings. Standard panel borders retain the reference green line weight.
- LiveGraph no longer paints a synthetic moving sweep beam, glow pen or moving point. It now draws a crisp pixel-snapped stepped trace and subdued horizontal CRT scan bands. Data still updates from the real telemetry collection.

### Seven page layouts
- Hardware: textured metric frames and live sensor inventory.
- Tasks / Process Explorer: textured process inventory, selection/details and action console remain functional.
- Usage / Performance: six telemetry instruments now use full-height graph areas, uniform heading sizes and one phosphor color. The RAM graph binds to the populated RAM-percentage history.
- Logs: dedicated terminal title strip, compact command toolbar, event rows and selected-entry detail.
- Events: dedicated Windows Event Log title strip, controls, event table and selected-event detail.
- Network: dedicated link telemetry header, adapter summary, two large live traffic scopes and latency/transfer readouts.
- Settings: five existing settings sub-tabs retain their controls; the General tab is arranged as four textured CRT status/configuration panels.

The Overview bitmap skin is unchanged. Existing bindings, page routing, process controls, event filters, exports, network counters and settings commands were retained; this pass changes presentation and graph drawing, not their underlying behavior.

### Verification
- Release build: 0 warnings, 0 errors.
- WPF smoke suite: 15 PASS, 0 FAIL, 0 SKIP.
- Hardware provider: 135 valid readings.
- UI Automation navigated through Tasks, Hardware, Usage, Logs, Events, Network and Settings, captured each page, and returned to Overview.
- After the final layout adjustments, fresh screenshots of Performance, Network and Settings were inspected. Their chart regions now fill the available panel area and the Settings General page uses four balanced panels.
- Published executable: runtime/build/wpf/Monix.exe. The embedded CRT blank texture was verified in the published resource table.
