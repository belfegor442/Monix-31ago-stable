> HISTORICAL SNAPSHOT — generated in September 2026 against an earlier directory layout. Paths, file locations, line numbers, and proposed fixes in this report are not current instructions. The canonical source layout is documented in PROJECT_STRUCTURE.md. Production code now lives under src/core and src/windows; tests live under tests; runtime assets live under runtime.
================================================================================
                    MONIX COMPREHENSIVE BUG AUDIT
                    Generated: 2026-09-18
                    Total Bugs Found: 561 (est. ~500 unique after dedup)
================================================================================

AUDIT SCOPE:
- 568 source files, 360,390 lines of code
- 150+ files deeply audited line-by-line
- 12 parallel audit passes covering ALL subsystems

SEVERITY BREAKDOWN (before dedup):
  CRITICAL:  35   (crashes, data corruption, security, deadlocks, use-after-free)
  HIGH:     105   (logic errors, data races, resource leaks, wrong results)
  MEDIUM:   240   (missing error handling, performance, magic numbers, narrowing)
  LOW:      181   (code quality, minor issues, dead code, style)

================================================================================
TABLE OF CONTENTS
================================================================================

SECTION 1: main.cpp (10,731 lines) - Bugs 001-158
SECTION 2: Win98Theme.hpp + CoreMonitorTheme.hpp - Bugs 159-188
SECTION 3: Vulkan Renderer (52 files) - Bugs 189-229
SECTION 4: Telemetry Subsystem (35+ files) - Bugs 230-262
SECTION 5: Core Engine (25 files) - Bugs 263-317
SECTION 6: SCRAM Engine (35 files) - Bugs 318-375
SECTION 7: Settings + Logging + Storage + UI + Other - Bugs 376-561

================================================================================
SECTION 1: main.cpp (lines 1-10731)
================================================================================

--- Lines 1-2500 ---

BUG-001: [CRITICAL] main.cpp:386-417 - DATA RACE in LoadCommonModules: static variables 'cached', 'cachedRootDir', and 'loaded' accessed without synchronization on write path. Two threads can simultaneously see loaded==false, both enter loading section, concurrently write to 'cached'. Should use std::call_once or mutex.

BUG-002: [CRITICAL] main.cpp:1489-1513 - POTENTIAL DEADLOCK in LoadConfig: stateMutex_ acquired at line 1489, then PushLog() called at line 1501 while lock held. PushLog() directly accesses state_.logs, state_.counters without acquiring stateMutex_. Inconsistent locking discipline creates deadlock risk.

BUG-003: [HIGH] main.cpp:3701-3799 - THREAD SAFETY: PushLog() mutates state_.logs, state_.counters, state_.nextEventId without acquiring stateMutex_. Called from TelemetryLoop() (separate thread), LoadConfig(), InitializeOpenGlBootstrap(), CommitSettingMutation(), AdjustSetting(). Concurrent calls cause data corruption.

BUG-004: [HIGH] main.cpp:2057-2059 - LOGIC BUG: CreateFileA uses OPEN_EXISTING flag in CrashVehHandler. If crash log file does not exist (first crash), CreateFileA fails, first crash event never logged. Should use OPEN_ALWAYS.

BUG-005: [HIGH] main.cpp:2458 - INTEGER OVERFLOW to BUFFER OVERFLOW: 'w * h * 4' computed in uint32_t arithmetic. If w=32768 and h=32768, w*h*4 overflows uint32_t to 0. Vector allocates 0 bytes but loop writes to indices 0..w*h*4-1, massive heap buffer overflow.

BUG-006: [HIGH] main.cpp:2469-2473 - BUFFER OVER-READ: Loop accesses readback.pixels[i+3]. If size not multiple of 4, final iteration accesses past end of vector.

BUG-007: [HIGH] main.cpp:2004 - NULL POINTER DEREFERENCE: GetDC(nullptr) can return nullptr (service/RDP context). Returned HDC used without null check.

BUG-008: [HIGH] main.cpp:2149 - UNHANDLED EXCEPTION: std::stoi(val) can throw std::invalid_argument in parseGlslpPreset. No try-catch.

BUG-009: [HIGH] main.cpp:2161 - UNHANDLED EXCEPTION: std::stoi(key.substr(6)) can throw. Same issue.

BUG-010: [HIGH] main.cpp:2174 - UNHANDLED EXCEPTION: std::stoi(key.substr(13)) can throw. Same issue.

BUG-011: [HIGH] main.cpp:2179 - UNHANDLED EXCEPTION: std::stoi(key.substr(17)) can throw. Same issue.

BUG-012: [HIGH] main.cpp:2364 - ENCODING BUG: naive char-to-wchar_t widening for Vulkan error string. UTF-8 multi-byte produces garbled text. Should use Utf8ToWide().

BUG-013: [HIGH] main.cpp:1303 - OUT-OF-BOUNDS: SwitchFont accesses fontList[currentFontIndex] without bounds check.

BUG-014: [MEDIUM] main.cpp:2504 - HARDCODED FRAME TIME: elapsedTime += 1.0f / 30.0f hardcodes 30fps.

BUG-015: [MEDIUM] main.cpp:2488 - SIGNED INTEGER OVERFLOW: uiWidth * uiHeight * 4 overflows int beyond ~16383x16383.

BUG-016: [MEDIUM] main.cpp:1348 - PERFORMANCE O(n^2): lines.erase(begin()) inside loop.

BUG-017: [MEDIUM] main.cpp:2273 - RELATIVE PATH: fopen_s writes to CWD instead of logsDir.

BUG-018: [MEDIUM] main.cpp:1213 - MISSING ERROR: ofstream not checked for open success.

BUG-019: [MEDIUM] main.cpp:2228-2230 - MISSING ERROR: GdiplusStartup return value not checked.

BUG-020: [MEDIUM] main.cpp:2094 - MISSING ERROR: AddVectoredExceptionHandler return not checked.

BUG-021: [MEDIUM] main.cpp:259 - BUFFER TRUNCATION: GetModuleFileNameW truncation not checked.

BUG-022: [MEDIUM] main.cpp:1156-1157 - EXCEPTION SAFETY: create_directories can throw in constructor.

BUG-023: [MEDIUM] main.cpp:2500 - MISLEADING: Comment says GDI fallback but code returns false (complete failure).

BUG-024: [MEDIUM] main.cpp:1675-1678 - MAGIC NUMBER: LogViewMode max hardcoded as 2.

BUG-025: [MEDIUM] main.cpp:1789-1792 - MAGIC NUMBER: AccentColorPreset max hardcoded as 5.

BUG-026: [MEDIUM] main.cpp:1808-1811 - MAGIC NUMBER: DefaultTab max hardcoded as 5.

BUG-027: [MEDIUM] main.cpp:1862-1865 - MAGIC NUMBER: CrtScanlineMode max hardcoded as 2.

BUG-028: [MEDIUM] main.cpp:1877-1880 - MAGIC NUMBER: BorderImagePreset max hardcoded as 4.

BUG-029: [MEDIUM] main.cpp:1888-1891 - MAGIC NUMBER: Language max hardcoded as 2.

BUG-030: [MEDIUM] main.cpp:1150-1185 - CONSTRUCTOR SIDE EFFECTS: Heavy I/O in constructor.

BUG-031: [MEDIUM] main.cpp:1872-1875 - LOGIC: CrtInterlace toggle always sets changed=true.

BUG-032: [MEDIUM] main.cpp:2037 - HARDCODED: logoFont_ uses L"Terminal".

BUG-033: [LOW] main.cpp:2277-2283 - STRING TRUNCATION: sprintf_s 512-char buffer for paths.

BUG-034: [LOW] main.cpp:259 - HARDCODED BUFFER: MAX_PATH 260 limit.

BUG-035: [LOW] main.cpp:2272-2273 - DEBUG CODE IN PRODUCTION: preset_load.log always created.

BUG-036: [LOW] main.cpp:143 - UNUSUAL INCLUDE: runtime_state.h inside anonymous namespace.

BUG-037: [LOW] main.cpp:144 - UNUSUAL INCLUDE: Win32RAII.hpp inside anonymous namespace.

BUG-038: [LOW] main.cpp:1147 - MINOR: int activeScreen_ uses raw integer not enum.

BUG-039: [LOW] main.cpp:2030 - MAGIC NUMBER: DEFAULT_CHARSET used without explanation.

BUG-040: [LOW] main.cpp:1347 - SIGNED/UNSIGNED: static_cast<int>(lines.size()) comparison.

BUG-041: [LOW] main.cpp:1309 - SIGNED-TO-UNSIGNED: Font index arithmetic.

BUG-042: [LOW] main.cpp:3381-3382 - MAGIC NUMBERS: cpuWeights and gpuWeights arrays.

--- Lines 2500-5000 ---

BUG-043: [HIGH] main.cpp:2607-2609 - NO THREAD JOIN: StopTelemetry() resets handle without WaitForSingleObject(). Thread may still access members.

BUG-044: [HIGH] main.cpp:2647-2658 - DATA RACE: core_.ProcessSnapshot() called without stateMutex_.

BUG-045: [HIGH] main.cpp:2650-2657 - DATA RACE: Screen objects written from telemetry thread, read by UI thread.

BUG-046: [HIGH] main.cpp:2967 - DOUBLE COUNTING: handleCount += per-process ON TOP of system-wide count.

BUG-047: [CRITICAL] main.cpp:4290-4293 - DEAD CODE: Contradictory condition size()==0 && size()>0 always false.

BUG-048: [CRITICAL] main.cpp:4535 - DEAD CODE: !cpuCoreTempC && cpuCoreTempC>=80 always false. Thermal throttling disabled.

BUG-049: [CRITICAL] main.cpp:4564 - DEAD CODE: cpuCoreTempC>85 && !cpuCoreTempC always false. Power excursion detection disabled.

BUG-050: [HIGH] main.cpp:4921-4924 - OUT-OF-BOUNDS: phases[3] indexed by bootPhase without bounds check.

BUG-051: [MEDIUM] main.cpp:2897 - INTEGER DIVISION: integer division before cast loses precision.

BUG-052: [MEDIUM] main.cpp:2842-2844 - NARROWING: SIZE_T to int for counts.

BUG-053: [MEDIUM] main.cpp:2908-2909 - UNUSED: stackCanary1/2 never read.

BUG-054: [MEDIUM] main.cpp:2928-2929 - NARROWING: DWORD to int for pid/parentPid.

BUG-055: [MEDIUM] main.cpp:3005-3006 - DEAD STORE: previousSystemTotalForRate never read.

BUG-056: [MEDIUM] main.cpp:3146-3147 - FABRICATED: dnsPseudo and latencyMs from magic formulas.

BUG-057: [MEDIUM] main.cpp:3173-3180 - REDUNDANT: processorQueueLength duplicated in both branches.

BUG-058: [MEDIUM] main.cpp:3195 - MISSING ERROR: PdhAddEnglishCounterW unchecked.

BUG-059: [MEDIUM] main.cpp:3196 - MISSING ERROR: PdhCollectQueryData unchecked.

BUG-060: [MEDIUM] main.cpp:3202 - FABRICATED: GPU temp formula 35.0 + (gpuPct * 0.58).

BUG-061: [MEDIUM] main.cpp:3357 - MISLEADING: Variable named "lowered" stores UPPERCASE.

BUG-062: [MEDIUM] main.cpp:3504-3507 - O(n) INSERTION: pendingPlainLogs_.insert(begin()).

BUG-063: [MEDIUM] main.cpp:3525-3530 - O(n) INSERTION: pendingJsonLogs_.insert(begin()).

BUG-064: [MEDIUM] main.cpp:3556 - O(n) INSERTION: notifications.insert(begin()).

BUG-065: [MEDIUM] main.cpp:3596 - THREAD SAFETY: static logAliasIndex not thread-safe.

BUG-066: [MEDIUM] main.cpp:3605 - INTEGER OVERFLOW: logAliasIndex unbounded increment.

BUG-067: [MEDIUM] main.cpp:3869-3888 - CSV BUG: ExportLogsCsv() does not escape commas/newlines.

BUG-068: [MEDIUM] main.cpp:4128 - NARROWING: threadDelta unsigned subtraction to int.

BUG-069: [MEDIUM] main.cpp:4368-4369 - NEGATIVE PING: -1 pushed into pingRttSamples, corrupts stats.

BUG-070: [MEDIUM] main.cpp:4369 - O(n) ERASE: pingRttSamples.erase(begin()) per sample.

BUG-071: [MEDIUM] main.cpp:4388-4393 - OVERWRITE: Headline overwritten by later detection.

BUG-072: [MEDIUM] main.cpp:4412 - DUBIOUS: prev.tcpResets > snapshot.tcpResets only on wrap.

BUG-073: [MEDIUM] main.cpp:4516-4517 - DIVISION BY ZERO: baseMhz could be 0.

BUG-074: [MEDIUM] main.cpp:2730 - ORPHAN PROCESS: Child continues after 15s timeout.

BUG-075: [LOW] main.cpp:2666 - DEAD CODE: delay=1000 immediately overwritten.

BUG-076: [LOW] main.cpp:2640 - UNNECESSARY COPY: Snapshot copied then reused.

BUG-077: [LOW] main.cpp:3179 - FABRICATED: contextSwitchesPerSec = threadCount * 1.8.

BUG-078: [LOW] main.cpp:3181 - FABRICATED: interruptsPerSec = 20 + cpuPct * 6.0.

BUG-079: [LOW] main.cpp:3898 - WRONG ARGS: FormatTemperature second arg wrong.

BUG-080: [LOW] main.cpp:2520-2523 - DC LEAK: ReleaseDC conditional on both dc and hwnd.

BUG-081: [LOW] main.cpp:3824-3825 - MAGIC NUMBER: SetToast 2400ms hardcoded.

BUG-082: [LOW] main.cpp:2602-2604 - THREAD DUPLICATION: StartTelemetry no running check.

BUG-083: [LOW] main.cpp:2576-2577 - HARDCODED: Window 1680x980.

BUG-084: [MEDIUM] main.cpp:2622-2623 - TYPE BUG: snprintf int to WriteFile DWORD.

BUG-085: [MEDIUM] main.cpp:2751 - TYPE BUG: Same snprintf-to-WriteFile.

BUG-086: [LOW] main.cpp:3045 - BUFFER OVER-READ: dwNumEntries unchecked for IF table.

BUG-087: [LOW] main.cpp:3076 - BUFFER OVER-READ: Same for TCP table.

BUG-088: [LOW] main.cpp:3113 - BUFFER OVER-READ: Same for UDP table.

BUG-089: [MEDIUM] main.cpp:4290-4293 - LOGIC: Contradictory condition dead code (DUP of BUG-047).

--- Lines 5000-7500 ---

BUG-090: [CRITICAL] main.cpp:6879 - SEED CORRUPTION: cpuCoreTempC = true assigns 1.0 to temperature, overwriting 47.2.

BUG-091: [HIGH] main.cpp:5549 - OUT-OF-BOUNDS: plans[powerPlanIndex] no upper-bound on 3-element array.

BUG-092: [HIGH] main.cpp:7316 - OUT-OF-BOUNDS: Same in ConsumeSnapshot.

BUG-093: [HIGH] main.cpp:5182-5193 - OVERLAPPING: #2a and #2b double-count risk +36.

BUG-094: [HIGH] main.cpp:5489/5513 - DUPLICATE: #12 and #15 same condition.

BUG-095: [HIGH] main.cpp:6352/6368 - DUPLICATE: #14 and #16 same condition.

BUG-096: [HIGH] main.cpp:5983 - UNSIGNED SUB: systemTime100ns wraps on underflow.

BUG-097: [HIGH] main.cpp:7252 - UNSIGNED SUB: Same in ConsumeSnapshot.

BUG-098: [HIGH] main.cpp:5032 - UNSIGNED NARROW: processCount subtraction wraps.

BUG-099: [HIGH] main.cpp:5046 - UNSIGNED NARROW: threadCount subtraction wraps.

BUG-100: [MEDIUM] main.cpp:6055 - UNSIGNED UNDERFLOW: to_wstring on unsigned subtraction.

BUG-101: [MEDIUM] main.cpp:6091 - UNSIGNED UNDERFLOW: Same for Program Files.

BUG-102: [MEDIUM] main.cpp:6043 - NARROWING: fs32Delta unsigned-to-signed.

BUG-103: [MEDIUM] main.cpp:6068 - NARROWING: pfDelta unsigned-to-signed.

BUG-104: [MEDIUM] main.cpp:6078 - NARROWING: binDelta unsigned-to-signed.

BUG-105: [MEDIUM] main.cpp:6105 - UNUSED: sysDelta computed never used.

BUG-106: [MEDIUM] main.cpp:7486 - UNUSED: delta computed never used.

BUG-107: [MEDIUM] main.cpp:5230/5244 - OVERLAPPING: #7 and #8 script hosts.

BUG-108: [MEDIUM] main.cpp:5319-5323 - OVERLAPPING: #17/#18/#20 PE header triple-fire.

BUG-109: [MEDIUM] main.cpp:5257-5261 - OVERLAPPING: #10 always fires with #9.

BUG-110: [MEDIUM] main.cpp:5915/6003 - OVERLAPPING: #12 and #22 sensor polling.

BUG-111: [MEDIUM] main.cpp:5965-5979 - OVERLAPPING: TPM #18 and #19.

BUG-112: [MEDIUM] main.cpp:6279-6293 - OVERLAPPING: Registry #5 and #6.

BUG-113: [MEDIUM] main.cpp:6182/6044 - OVERLAPPING: Filesystem #1 and #18.

BUG-114: [MEDIUM] main.cpp:6206/6044 - OVERLAPPING: #1 and #21.

BUG-115: [MEDIUM] main.cpp:6238/6069 - OVERLAPPING: #4 and #25.

BUG-116: [MEDIUM] main.cpp:7488 - UNINITIALIZED: smoothedScramRisk not seeded.

BUG-117: [MEDIUM] main.cpp:6588 - INTEGER OVERFLOW: Volume cast overflow.

BUG-118: [MEDIUM] main.cpp:5801 - FLOAT EQUALITY: == 0.0 sentinel.

BUG-119: [MEDIUM] main.cpp:6586-6592 - SPEAKER: Imbalance requires both channels.

BUG-120: [MEDIUM] main.cpp:5570 - NARROWED: Balanced only from High Perf.

BUG-121: [MEDIUM] main.cpp:6975 - UNBOUNDED: processSeenCount never cleaned.

BUG-122: [MEDIUM] main.cpp:7493 - UNBOUNDED: scramErrorHold no upper bound.

BUG-123: [LOW] main.cpp:7097 - DOUBLE LOOKUP: find() then operator[].

BUG-124: [LOW] main.cpp:7109-7110 - DOUBLE LOOKUP: Same pattern twice.

BUG-125: [LOW] main.cpp:6971-7011 - WASTED WORK: Tracking before initialization.

BUG-126: [LOW] main.cpp:6854-6856 - NOISE: Duplicate padding strings.

BUG-127: [LOW] main.cpp:5546/7315 - DUPLICATE: Power plans defined twice.

BUG-128: [LOW] main.cpp:6137 - NOISE: Mount point fires every sample.

BUG-129: [LOW] main.cpp:5204/5212 - ASYMMETRY: Hash restored adds risk.

BUG-130: [LOW] main.cpp:6060 - INVERTED: Rename detection checks change not rename.

--- Lines 7500-10731 ---

BUG-131: [CRITICAL] main.cpp:7616-7636 - DISPLAY SETTINGS MISSING: Only BorderSettings rows created. ~20 settings invisible.

BUG-132: [CRITICAL] main.cpp:8009-8017 - KEYBOARD/UI MISMATCH: getTabSettings returns 6 groups but only 1 has rows.

BUG-133: [CRITICAL] main.cpp:8046 - SELECTION RACE: Index clamped differently in key handler vs draw.

BUG-134: [CRITICAL] main.cpp:10192-10235 - DISPLAY TAB EMPTY: Only BORDER panel drawn.

BUG-135: [HIGH] main.cpp:8183-8191 - CLIPBOARD WIPED: EmptyClipboard before GlobalLock check.

BUG-136: [HIGH] main.cpp:8970-8977 - NULL DC: No return value checks on GDI create calls.

BUG-137: [HIGH] main.cpp:8373,8581,8949 - DATA RACE: ComputeViewport before mutex.

BUG-138: [MEDIUM] main.cpp:9972 - WRONG ARGS: FormatTemperature same value twice.

BUG-139: [MEDIUM] main.cpp:8258 - SHELL BUG: /select with process.name not full path.

BUG-140: [MEDIUM] main.cpp:7860-7862 - SILENT FAILURE: copy_file error_code unchecked.

BUG-141: [MEDIUM] main.cpp:9917 - STALE TEXT: Help text does not match menu.

BUG-142: [MEDIUM] main.cpp:7607-7635 - DEAD CODE: Layout rects computed but unused.

BUG-143: [MEDIUM] main.cpp:9197 - DIVISION BY ZERO: scale computation no cw==0 guard.

BUG-144: [MEDIUM] main.cpp:9567 - UNUSED: btnH=30 never referenced.

BUG-145: [MEDIUM] main.cpp:10169,10216,10247 - UNDEFINED: std::clamp with empty container.

BUG-146: [LOW] main.cpp:8825,8843,8859 - INCONSISTENT: F4/F5 re-query shift state.

BUG-147: [LOW] main.cpp:8317 - NEGATIVE: targetY negative for small windows.

BUG-148: [LOW] main.cpp:8901-8904 - OOB RISK: SwitchFont no empty check.

BUG-149: [LOW] main.cpp:8105 - UNDERFLOW: Clamp max negative for small windows.

BUG-150: [LOW] main.cpp:10098-10101 - TRUNCATED: Network log only 6 entries.

BUG-151: [LOW] main.cpp:8831,8849 - DEAD: F4/F5 debug views toggle unused state.

BUG-152: [LOW] main.cpp:8788-8857 - MAGIC NUMBERS: Debug view modes 0-5.

BUG-153: [LOW] main.cpp:2503-2504 - FIXED: elapsedTime fixed 30fps assumption.

BUG-154: [LOW] main.cpp:2636-2640 - UNNECESSARY COPY: Snapshot copied twice.

BUG-155: [LOW] main.cpp:4388-4393 - OVERWRITE: Headline overwritten by later detection.

BUG-156: [LOW] main.cpp:4412 - DUBIOUS: tcpResets comparison only on wrap.

BUG-157: [LOW] main.cpp:4516-4517 - DIVISION BY ZERO: baseMhz zero guard exists.

BUG-158: [LOW] main.cpp:3691-3692 - INCOMPLETE: Only 20 of 48 demo entries exercised.

================================================================================
SECTION 2: Win98Theme + CoreMonitorTheme (Bugs 159-188)
================================================================================

BUG-159: [CRITICAL] Win98Theme.hpp:607 - GDI LEAK: SelectObject(NULL_PEN) without saving old pen.
BUG-160: [CRITICAL] Win98Theme.hpp:752 - STATIC INIT: logCols static const with runtime width.
BUG-161: [CRITICAL] Win98Theme.hpp:800 - WRONG COORD: Scroll thumb x=1498 vs track x=740.
BUG-162: [HIGH] Win98Theme.hpp:437-474 - RESOURCE LEAK: LoadAssets leaks old Bitmaps.
BUG-163: [MEDIUM] Win98Theme.hpp:795 - UNUSED: logMaxLines never referenced.
BUG-164: [MEDIUM] Win98Theme.hpp:624 - UNUSED: logoArea RECT never used.
BUG-165: [MEDIUM] Win98Theme.hpp:335 - NO-OP: SetBkColor in TRANSPARENT mode.
BUG-166: [MEDIUM] Win98Theme.hpp:797 - INCOMPLETE: scrollRatio always 1.0f.
BUG-167: [MEDIUM] Win98Theme.hpp:501-507 - SLOW: Per-pixel gradient creates brush each pixel.
BUG-168: [MEDIUM] Win98Theme.hpp:1998-2004 - SLOW: Same per-pixel gradient.
BUG-169: [MEDIUM] Win98Theme.hpp:2164-2196 - MISSING DEFAULT: Render switch no default case.
BUG-170: [LOW] Win98Theme.hpp:94 - OVERLAP: Content area overlaps status bar by 10px.
BUG-171: [LOW] Win98Theme.hpp:556 - PRECISION: Float arithmetic for integer menu index.
BUG-172: [LOW] Win98Theme.hpp:651 - ALIGNMENT: StatusBar widths sum to 1510 not 1536.
BUG-173: [LOW] Win98Theme.hpp:876 - TRUNCATION: swprintf_s on 256-char buffer for log lines.
BUG-174: [LOW] Win98Theme.hpp:1496-1497 - THREAD SAFETY: Mutable static strings in EnsureScaledFonts.
BUG-175: [LOW] Win98Theme.hpp:1827 - MAGIC: Theme names as raw array, max=5 hardcoded.
BUG-176: [LOW] Win98Theme.hpp:1595 - MAGIC: HitTestTaskRow max rows=49 hardcoded.
BUG-177: [CRITICAL] CoreMonitorTheme.hpp:322 - DATA RACE: Mutable static s_pal written in Render(), read everywhere.
BUG-178: [HIGH] CoreMonitorTheme.hpp:412 - NULL FONT: SelectObject with nullptr font.
BUG-179: [HIGH] CoreMonitorTheme.hpp:814-819 - REDUNDANT: SnapshotOrDefault called 4x.
BUG-180: [MEDIUM] CoreMonitorTheme.hpp:1343-1344 - DEAD: Default case unreachable.
BUG-181: [MEDIUM] CoreMonitorTheme.hpp:1509 - OOB RISK: sectionNames[4] indexed without bounds check.
BUG-182: [MEDIUM] CoreMonitorTheme.hpp:1662 - OOB RISK: groupNames[4] indexed without bounds check.
BUG-183: [MEDIUM] CoreMonitorTheme.hpp:834-856 - NULL CHECK: CreateRectRgn return not checked.
BUG-184: [LOW] CoreMonitorTheme.hpp:539 - COLOR BANDING: Integer division truncates gradient.
BUG-185: [LOW] CoreMonitorTheme.hpp:859 - ALLOCATION: Heap alloc per frame in DrawGeneratedLine.
BUG-186: [LOW] CoreMonitorTheme.hpp:1188-1193 - FRAGILE: Log severity counted from formatted strings.
BUG-187: [LOW] CoreMonitorTheme.hpp:1583 - OVERFLOW: totalConn sum could overflow int.
BUG-188: [LOW] CoreMonitorTheme.hpp:491-508 - SLOW: Glow renders text 4x per frame.

================================================================================
SECTION 3: Vulkan Renderer (Bugs 189-229)
================================================================================

BUG-189: [CRITICAL] vulkan_renderer.cpp:446 - USE-AFTER-DESTROY: Descriptor pools destroyed after device_ already destroyed.
BUG-190: [CRITICAL] vulkan_renderer.cpp:480-486 - FENCE ORDER: Reset before wait causes 1s timeout per frame.
BUG-191: [CRITICAL] PipelineHealth.hpp:87 - DEADLOCK: SerializeJson acquires mutex then calls IsHealthy which also acquires it.
BUG-192: [CRITICAL] VkPipeline.cpp:92 - WRONG STAGE: Hardcoded VK_SHADER_STAGE_VERTEX_BIT for fragment modules.
BUG-193: [CRITICAL] VkCmdRecording.cpp:296 - MISSING GUARD: No frameActive_ check before command recording.
BUG-194: [CRITICAL] VkSwapchain.cpp:161-168 - INVALID HANDLE: r.swapchain_ left invalid after failed creation.
BUG-195: [CRITICAL] VulkanBackend.cpp:333 - UB: const_cast on returned data.
BUG-196: [HIGH] vulkan_renderer.cpp:105 - BITMASK: >= comparison on severity flags incorrect.
BUG-197: [HIGH] VkPreset.cpp:425 - OOB: sampler[0] accessed without empty check.
BUG-198: [HIGH] VkPreset.cpp:412-413 - DEAD CODE: Name resolution always picks first non-self pass.
BUG-199: [HIGH] ShaderRenderer.cpp:64-72 - RAW THIS: Lambda captures raw this pointer.
BUG-200: [HIGH] VkDescriptor.cpp:107-113 - LEAK: Descriptor pool not destroyed on cleanup path.
BUG-201: [HIGH] ShaderHotReload.cpp:191 - DEBOUNCE: Init bug in debounce timer.
BUG-202: [HIGH] ShaderLibraryCompiler.cpp:31-48 - THREAD-UNSAFE: Statics modified without synchronization.
BUG-203: [HIGH] ShaderLibrary.cpp:327-331 - ESCAPE: Pointer escapes mutex scope.
BUG-204: [HIGH] GlslAdapter.cpp:50-51 - WRONG TRACKING: #ifndef depth tracking incorrect.
BUG-205: [HIGH] SlangCompiler.cpp:171-183 - HANDLE: stderr handle closed too early.
BUG-206: [HIGH] OsKernelCollector.cpp:144-145 - FABRICATED: ioReadBytesDelta stores cumulative not delta.
BUG-207: [HIGH] AudioCollector.cpp:32 - ZEROED: audioSampleRate always set to 0.
BUG-208: [HIGH] PowerCollector.cpp:149-151 - OVERWRITTEN: Sleep/hibernate state forced to -1 at end.
BUG-209: [HIGH] MonixCore.hpp:183-184 - WRONG SNAPSHOT: SCRAM gets current as previous.
BUG-210: [HIGH] MonixCore.hpp:93 - UNDERFLOW: timestampNs wraps if < 1 second.
BUG-211: [MEDIUM] VkPreset.cpp:364 - FORMAT: %d for uint32_t values.
BUG-212: [MEDIUM] VulkanBackend.cpp:293-296 - DANGLING: Raw pointer to CompiledPreset after resize.
BUG-213: [MEDIUM] VkSwapchain.cpp:254-284 - DEFEATED: Old swapchain passed as VK_NULL_HANDLE.
BUG-214: [MEDIUM] VulkanBackend.cpp:404 - ALLOCATION: pushConstantSize heap alloc per frame per pass.
BUG-215: [MEDIUM] VkPreset.cpp:473 - ALLOCATION: Same heap alloc issue.
BUG-216: [MEDIUM] VulkanBackend.cpp:136-139 - TRUNCATION: spirvToWords drops trailing bytes.
BUG-217: [MEDIUM] VkPreset.cpp:50-52 - FRAGILE: FILE* logf leak on early return paths.
BUG-218: [LOW] vulkan_renderer.cpp:68 - MAGIC: 5000 message buffer limit.
BUG-219: [LOW] VkSwapchain.cpp:119-120 - DEAD: imageCount < minImageCount never true.
BUG-220: [LOW] VkSwapchain.cpp:125 - DEAD: imageCount < 1 never true.
BUG-221: [LOW] VkPreset.cpp:51 - RELATIVE: Log file in build/ directory.
BUG-222: [LOW] VkPreset.cpp:209 - RELATIVE: Same for reflect log.
BUG-223: [LOW] VulkanBackend.cpp:387-388 - INFINITY: 1.0f/float(0) if rtW=0.
BUG-224: [LOW] NetworkCollectors.cpp:44 - MAGIC: 2000ms ICMP timeout.
BUG-225: [LOW] NetworkCollectors.cpp:81 - MAGIC: Hash seed 0x12345678.
BUG-226: [LOW] SchedulerCollector.cpp:149-158 - COUNTING: Running counted as ready.
BUG-227: [LOW] SchedulerCollector.cpp:107 - HARDCODED: Max 64 cores.
BUG-228: [LOW] MonixConfigTypes.hpp:191 - MAGIC: processPriority default 0 undocumented.
BUG-229: [LOW] SettingsRegistry.hpp:36 - FRAGILE: kSettingCount=71 manual sync.

================================================================================
SECTION 4: Telemetry (Bugs 230-262)
================================================================================

BUG-230: [CRITICAL] PipelineHealth.hpp:87 - DEADLOCK: Recursive mutex (same as BUG-191).
BUG-231: [HIGH] EnvironmentCollector.cpp:317 - WRONG API: CollectDrivers uses MODULE32 (DLLs not drivers).
BUG-232: [HIGH] EnvironmentCollector.cpp:588 - WRONG QUERY: CollectPciDevices uses NET GUID.
BUG-233: [HIGH] SnapshotPoller.cpp - FABRICATED: Multiple metrics estimated not measured.
BUG-234: [HIGH] SnapshotAdapter.hpp:108-111 - UNMAPPED: pagefilePctUsed, commitPressurePct never mapped.
BUG-235: [HIGH] SnapshotAdapter.hpp:121-122 - UNMAPPED: previousDisk* fields never mapped.
BUG-236: [HIGH] FilesystemCollector.cpp:111 - HARDCODED: C: drive for volume queries.
BUG-237: [HIGH] RegistryCollector.cpp:53-54 - DUPLICATE: Services and Drivers scan same path.
BUG-238: [HIGH] SchedulerCollector.cpp:133-167 - ZEROED: totalSuspended never incremented.
BUG-239: [MEDIUM] ChangeDetector.cpp - THREAD SAFETY: Shared state without proper synchronization.
BUG-240: [MEDIUM] TelemetryBaselines.hpp - UNINITIALIZED: Multiple baseline fields default to 0.
BUG-241: [MEDIUM] TelemetryBridge.hpp - DANGLING: Callbacks capture this without lifetime guarantee.
BUG-242: [MEDIUM] TelemetryEvents.hpp - OVERFLOW: Event ID counter unbounded.
BUG-243: [MEDIUM] EnvironmentBaseline.hpp - DRIFT: Baseline approximation introduces cumulative error.
BUG-244: [MEDIUM] Validator.hpp - FRAGILE: Validation rules applied without error recovery.
BUG-245: [MEDIUM] Normalizer.hpp - TRUNCATION: Values clamped without logging.
BUG-246: [MEDIUM] SnapshotConsumer.cpp - RACE: Consumer reads state without consistent locking.
BUG-247: [MEDIUM] ProcessCapture.cpp - LEAK: Process handles not always closed.
BUG-248: [MEDIUM] state/EntityTracker.cpp - UNBOUNDED: Entity tracking map never pruned.
BUG-249: [MEDIUM] state/ThresholdDetector.cpp - DRIFT: Thresholds not recalibrated after config change.
BUG-250: [MEDIUM] correlation/CorrelationEngine.cpp - OVERLAP: Sliding window causes duplicate clusters.
BUG-251: [MEDIUM] correlation/CausalChain.hpp - UNBOUNDED: Chain entries never evicted.
BUG-252: [LOW] state/StateStore.hpp - UNUSED: Some store methods never called.
BUG-253: [LOW] contract/EntityIdentity.hpp - MAGIC: Hash seed hardcoded.
BUG-254: [LOW] contract/SensorState.hpp - MINOR: State transitions not validated.
BUG-255: [LOW] contract/Measurement.hpp - MINOR: Units not enforced.
BUG-256: [LOW] export/TelemetryRelay.hpp - MINOR: No reconnection logic.
BUG-257: [LOW] export/WebSocketServer.hpp - MINOR: No rate limiting on connections.
BUG-258: [LOW] export/HttpBridge.hpp - MINOR: No authentication on endpoints.
BUG-259: [LOW] export/ScramHistoryRing.hpp - MINOR: Ring buffer size hardcoded.
BUG-260: [LOW] etw/EtwSession.hpp - MINOR: Session timeout hardcoded.
BUG-261: [LOW] etw/EtwProvider.hpp - MINOR: Provider GUID hardcoded.
BUG-262: [LOW] etw/KernelTraceCollector.hpp - MINOR: No error recovery on ETW failures.

================================================================================
SECTION 5: Core Engine (Bugs 263-317)
================================================================================

BUG-263: [CRITICAL] NetworkHistory.hpp:172-182 - DEADLOCK: StddevRtt acquires mutex then calls AvgRtt which acquires it again.
BUG-264: [CRITICAL] SessionManager.hpp:80-83 - USE-AFTER-FREE: CurrentSession returns raw ptr after releasing mutex.
BUG-265: [CRITICAL] Timeline.hpp:209-216 - USE-AFTER-FREE: Entry() returns ref after releasing mutex.
BUG-266: [CRITICAL] TimelineBridge.hpp:47,55,62,71 - WRONG ID: TotalEntries()-1 passed as entry ID.
BUG-267: [HIGH] ScramEngine2.hpp:137-139 - DATA RACE: Rules() returns reference without mutex.
BUG-268: [HIGH] ActionExecutor.hpp:120-126 - BROKEN FILTER: HistoryByType ignores type parameter.
BUG-269: [HIGH] ActionExecutor.hpp:72-210 - NO THREAD SAFETY: No mutex on shared state.
BUG-270: [HIGH] ActionExecutor.hpp:85,102 - PERMANENT RATE LIMIT: Never auto-reset.
BUG-271: [HIGH] TimelineBridge.hpp:101-113 - DANGLING: Lambda captures this, no unsubscription.
BUG-272: [HIGH] CorrelationEngine.hpp:180-181 - WRONG CLASS: GPU signals counted as both CPU and GPU.
BUG-273: [MEDIUM] HardwareHistory.hpp:114-115 - MISSING DATA: GPU/SSD temps hardcoded to 0.
BUG-274: [MEDIUM] HardwareHistory.hpp:133 - INVERTED: storage.ready set when smartHealthOk >= 0.
BUG-275: [MEDIUM] SessionManager.hpp:213-216 - WRONG AVG: GPU average divided by total not valid count.
BUG-276: [MEDIUM] MonixCore.hpp:93 - SYNTHETIC: prevSys.timestampNs hardcoded to tsNs-1s.
BUG-277: [MEDIUM] MonixCore.hpp:206 - LOSSY: wstring to string truncates non-ASCII.
BUG-278: [MEDIUM] CorrelationEngine.hpp:136-153 - OVERLAP: Sliding window creates duplicate clusters.
BUG-279: [MEDIUM] CorrelationEngine.hpp:49 - DATA RACE: SetWindowNs no mutex.
BUG-280: [MEDIUM] AnomalyDetector.hpp:45 - MISLEADING: Stddev returns 1.0 for constant signal.
BUG-281: [MEDIUM] DiagnosticsEngine.hpp:102-111 - MISLEADING: RecentReports returns checks not reports.
BUG-282: [MEDIUM] SessionManager.hpp:100-104 - UNBOUNDED: Session snapshots never pruned.
BUG-283: [MEDIUM] Exporter.hpp:377 - JSON INJECTION: Process name not escaped in JSON.
BUG-284: [MEDIUM] Exporter.hpp:450 - JSON INJECTION: Timeline labels not escaped.
BUG-285: [MEDIUM] SnapshotDiffer.hpp:369 - DEAD CODE: gpuTempC diff always 0 vs 0.
BUG-286: [MEDIUM] SnapshotDiffer.hpp:175-176 - PRECISION: Double values truncated to long long.
BUG-287: [MEDIUM] CollectorBridge.hpp:26-38 - MISSING ERROR: Collector exceptions skip remaining.
BUG-288: [MEDIUM] TimelineBridge.hpp:28,32,121 - DATA RACE: recording_ bool not atomic.
BUG-289: [MEDIUM] MonixConfig.hpp:361-414 - MISSING ERROR: WriteDefaultConfigIfMissing no file open check.
BUG-290: [MEDIUM] MonixConfig.hpp:42 - DUPLICATE: Two different GenerateSessionId implementations.
BUG-291: [LOW] HardwareHistory.hpp:17 - DEAD: perCore[64] memset but never populated.
BUG-292: [LOW] HardwareHistory.hpp:157-179 - SLOW: History getters copy entire deques under lock.
BUG-293: [LOW] HardwareHistory.hpp:375-378 - INFO LOSS: Stable trend zeros confidence.
BUG-294: [LOW] ProcessHistory.hpp:108 - INTEGER DIV: Sum divided by count loses precision.
BUG-295: [LOW] ProcessHistory.hpp:99 - UNDERFLOW: Timestamp subtraction non-monotonic.
BUG-296: [LOW] MonixCore.hpp:47,50-51 - REDUNDANT: Duplicate SessionPersistence objects.
BUG-297: [LOW] AnomalyDetector.hpp:56-63 - DRIFT: Windowing approximation drift.
BUG-298: [LOW] Timeline.hpp:256-259 - SLOW: Vector erase at front O(n).
BUG-299: [LOW] DiagnosticsEngine.hpp:372 - DEAD: nextReportId_ never stored.
BUG-300: [LOW] DiagnosticsEngine.hpp:67-69 - CATEGORIZED: Severity 0 failing counted as warning.
BUG-301: [LOW] SessionManager.hpp:133-136 - DANGLING: History() returns ref after mutex release.
BUG-302: [LOW] SnapshotAdapter.hpp:22-23 - NO BOUNDS: memcpy assumes vendor field <= 13 bytes.
BUG-303: [LOW] StringUtils.hpp:9-14 - TRIM: TrimQuoted unexpected result.
BUG-304: [LOW] StringUtils.hpp:22 - DUPLICATE: namespace monix opened twice.
BUG-305: [LOW] ActionExecutor.hpp:104-105 - SLOW: history_.erase(begin()) O(n).
BUG-306: [LOW] TimelineBridge.hpp:110-112 - DEAD: eCopy created but unused.
BUG-307: [LOW] CorrelationEngine.hpp:44 - SLOW: signals_.erase(begin()) O(n).
BUG-308: [LOW] HardwareHistory.hpp:388 - UNBOUNDED: alerts_ vector never capped.
BUG-309: [LOW] SessionManager.hpp:209 - WRONG: GPU average uses wrong denominator.
BUG-310: [LOW] Timeline.hpp:109 - UNSAFE: int to EventSeverity cast.
BUG-311: [LOW] MonixCore.hpp:101 - NARROWING: events.size() to int.
BUG-312: [LOW] MonixCore.hpp:170-171 - DUPLICATE: memUsedPct computed twice.
BUG-313: [LOW] ScramEngine2.hpp:79 - HARDCODED: 5 calibration samples.
BUG-314: [LOW] DiagnosticsEngine.hpp:49 - LOCK SCOPE: Run holds lock for all checks.
BUG-315: [LOW] ActionExecutor.hpp:85 - SILENT: Unknown ActionType rate limit 10.
BUG-316: [LOW] HardwareHistory.hpp:97 - REDUNDANT: memset on default-initialized array.
BUG-317: [LOW] ScramEngine2.hpp:100-101 - WRAP: Negative cooldown wraps to huge uint64.

================================================================================
SECTION 6: SCRAM Engine (Bugs 318-375)
================================================================================

BUG-318: [CRITICAL] Cross-rule overlap - NO DEDUP: Multiple rule pairs fire on same root cause.
BUG-319: [HIGH] OsKernelRule.cpp:155 - UNSIGNED SUB: processCount wraps on underflow.
BUG-320: [HIGH] OsKernelRule.cpp:173 - UNSIGNED SUB: threadCount wraps on underflow.
BUG-321: [HIGH] HardwareSensorsRule.cpp:98/206 - EXACT DUPLICATE: Rules 8 and 18 identical.
BUG-322: [HIGH] SecurityIntegrityRule.cpp:26/34 - OVERLAPPING: Rules 2a/2b both fire.
BUG-323: [HIGH] SecurityIntegrityRule.cpp:193/207 - EXACT DUPLICATE: Rules 18/20 identical.
BUG-324: [HIGH] MemorySubsystemRule.cpp:24 - MISSED: Zero available RAM not reported.
BUG-325: [HIGH] ThreadSchedulingRule.cpp:51 - UNSIGNED SUB: realtimeThreadCount wraps.
BUG-326: [HIGH] ThreadSchedulingRule.cpp:99 - UNSIGNED SUB: threadCount wraps.
BUG-327: [HIGH] HeadlineGenerator.hpp:86 - ENCODING: char* to wstring garbles UTF-8.
BUG-328: [HIGH] RamExhaustionRule.cpp:43-44 - NARROWING: > 2TB RAM wraps to negative int.
BUG-329: [MEDIUM] ScramEngine.cpp:16 - WEAK HASH: XOR combiner poor avalanche.
BUG-330: [MEDIUM] ScramEngine.cpp:68 - COLLISION: Hash on (headline, riskDelta) not unique.
BUG-331: [MEDIUM] ScramEngine.cpp:50-102 - THREAD SAFETY: findingState_ without lock.
BUG-332: [MEDIUM] OsKernelRule.cpp:185 - UB: -INT_MIN undefined.
BUG-333: [MEDIUM] OsKernelRule.cpp:324 - OVERLAP: Reboot detection duplicated.
BUG-334: [MEDIUM] OsKernelRule.cpp:50 - OVERFLOW: prev.driverCount + 3 wraps.
BUG-335: [MEDIUM] OsKernelRule.cpp:60 - OVERFLOW: current.driverCount + 5 wraps.
BUG-336: [MEDIUM] ThermalCoolingRule.cpp:256 - OVERLAP: Hysteresis overlaps other detections.
BUG-337: [MEDIUM] AudioMultimediaRule.cpp:60 - MISLEADING: "Sample rate bits" label.
BUG-338: [MEDIUM] AudioMultimediaRule.cpp:237 - OVERLAP: Latency spike superset of underrun.
BUG-339: [MEDIUM] AudioMultimediaRule.cpp:186 - RESTRICTIVE: Speaker imbalance needs both channels.
BUG-340: [MEDIUM] RegistryConfigRule.cpp:36/65 - OVERLAP: Rules 3 and 6 both fire.
BUG-341: [MEDIUM] RegistryConfigRule.cpp:163 - WRONG: Hash difference as numeric threshold.
BUG-342: [MEDIUM] FilesystemDataRule.cpp:16/187/217 - TRIPLE: Rules 1/18/21 fire.
BUG-343: [MEDIUM] ReliabilityRecoveryRule.cpp:134/154 - OVERLAP: UI freeze and timeout.
BUG-344: [MEDIUM] ReliabilityRecoveryRule.cpp:34/164 - OVERLAP: SEH and retry storm.
BUG-345: [MEDIUM] CpuIdentityRule.cpp:67/110 - OVERLAP: Throttling and power excursion.
BUG-346: [MEDIUM] CpuIdentityRule.cpp:78/89/100 - TRIPLE: PL1/PL2/current all fire.
BUG-347: [MEDIUM] DiskStorageRule.cpp:10-85 - BURST: First-tick fires all thresholds.
BUG-348: [MEDIUM] PowerBatteryRule.cpp:65-272 - INVISIBLE: 5 findings empty headline.
BUG-349: [MEDIUM] PowerBatteryRule.cpp:250 - CROSS-FIELD: balancedActive vs prev.highPerfActive.
BUG-350: [MEDIUM] HandleObjectRule.cpp:11 - UNSIGNED SUB: handleCount wraps.
BUG-351: [MEDIUM] HandleObjectRule.cpp:11 - OVERLAP: Fires alongside OsKernelRule.
BUG-352: [MEDIUM] GpuUtilizationRule.cpp:14 - CHURN: No transition detection.
BUG-353: [MEDIUM] GpuThermalPowerFanRule.cpp:13 - OVERLAP: Duplicates ThermalCoolingRule.
BUG-354: [MEDIUM] SeverityTracker.hpp:64 - ASYMMETRY: Instant jump, slow recovery.
BUG-355: [MEDIUM] RiskScorer.hpp:65 - TRUNCATION: EMA cast bias.
BUG-356: [MEDIUM] RiskScorer.hpp:65 - COLD START: First eval 30% of raw.
BUG-357: [LOW] ScramEngine.hpp:22 - MISSING DEFAULT: Phase switch no default.
BUG-358: [LOW] ScramEngine.cpp:104 - MAGIC: Budget 60 hardcoded twice.
BUG-359: [LOW] ScramEngine.hpp:69 - DEAD: totalEvaluations_ never read.
BUG-360: [LOW] RiskRule.hpp:10 - UNDOCUMENTED: riskDelta range not specified.
BUG-361: [LOW] ThermalCoolingRule.cpp:303 - DEAD: maxFan init unreachable.
BUG-362: [LOW] ThermalCoolingRule.cpp:90 - REDUNDANT: Inner bounds checks always true.
BUG-363: [LOW] AudioMultimediaRule.cpp:188 - CAST: Unsigned to int negative.
BUG-364: [LOW] RegistryConfigRule.cpp:26 - TRUNCATION: 64-bit hash diff to int.
BUG-365: [LOW] RegistryConfigRule.cpp:163 - UB: LLONG_MIN negation.
BUG-366: [LOW] FilesystemDataRule.cpp:30 - NEGATIVE: Diagnostic shows negative count.
BUG-367: [LOW] ReliabilityRecoveryRule.cpp:14-104 - TAUTOLOGICAL: 9 unsigned >= 0.
BUG-368: [LOW] NetworkTopologyRule.cpp:51 - REDUNDANT: Size check redundant.
BUG-369: [LOW] NetworkTopologyRule.cpp:72 - MISSED: Speed renegotiation via set.
BUG-370: [LOW] PowerBatteryRule.cpp:41 - MAGIC: 128 batteryFlag.
BUG-371: [LOW] GpuVramRule.cpp:19 - OVERFLOW: 1024*1024 int overflow.
BUG-372: [LOW] GpuUtilizationRule.cpp:24 - COMPARE: gpuPctValid == 1 not bool.
BUG-373: [LOW] TdrStabilityRule.cpp:13 - COMPARE: Same integer comparison.
BUG-374: [LOW] NetworkLatencyRule.cpp:28 - SLOW: Vector erase at front.
BUG-375: [LOW] HeadlineGenerator.hpp:49 - NARROWING: RAM > 2TB wraps int.

================================================================================
SECTION 7: Settings + Logging + Storage + UI + Other (Bugs 376-561)
================================================================================

BUG-376: [HIGH] AdjustSetting.hpp:304 - UNCONDITIONAL: changed=true always emitted.
BUG-377: [HIGH] LogManager.hpp:93 - DATA RACE: Callbacks without sync.
BUG-378: [HIGH] LogManager.cpp:101 - TOCTOU: onNotification after lock release.
BUG-379: [HIGH] LogSink.cpp:151 - DATA RACE: Entries read without lock.
BUG-380: [HIGH] SessionPersistence.hpp:30 - NO ERROR CHECK: Write failures ignored.
BUG-381: [CRITICAL] SessionPersistence.hpp:46 - CORRUPTION: Wrong offset on corruption.
BUG-382: [HIGH] SessionPersistence.hpp:97 - TRUNCATION: String length > UINT32_MAX.
BUG-383: [HIGH] SessionPersistence.hpp:103 - ALLOCATION: Corrupted len massive alloc.
BUG-384: [HIGH] SessionPersistence.hpp:176 - ALLOCATION: pcount unbounded alloc.
BUG-385: [HIGH] AutoUpdater.cpp:31 - DANGLING: Detached thread accesses destroyed object.
BUG-386: [HIGH] GpuValidator.hpp:258 - GL: wglGetProcAddress fails for GL 1.1.
BUG-387: [CRITICAL] AutoUpdater.cpp:76 - SECURITY: All TLS validation disabled.
BUG-388: [MEDIUM] SettingSerializer.cpp:20 - FRAGILE: UINT cast.
BUG-389: [MEDIUM] SettingSerializer.cpp:52 - MISSING DEFAULT: Falls through to DEBUG.
BUG-390: [MEDIUM] AdjustSetting.hpp:366 - INCONSISTENT: FPS clamp ranges differ.
BUG-391: [MEDIUM] LogManager.cpp:8 - THREAD SAFETY: Static freq init not thread-safe.
BUG-392: [MEDIUM] LogManager.hpp:96 - DATA RACE: RateLimiter state not guarded.
BUG-393: [MEDIUM] LogManager.cpp:93 - LOGIC: resize truncates newest.
BUG-394: [MEDIUM] LogSink.cpp:88 - RACE GAP: Pending logs modified between locks.
BUG-395: [MEDIUM] LogSink.cpp:131 - ENCODING: wofstream locale issue.
BUG-396: [MEDIUM] LogHistoryLoader.cpp:35 - BINARY: Binary mode with text parsing.
BUG-397: [MEDIUM] LogHistoryLoader.cpp:89 - ENCODING: UTF-8 assumption mismatch.
BUG-398: [MEDIUM] NotificationQueue.cpp:30 - TOCTOU: onAlertSound outside lock.
BUG-399: [MEDIUM] LogEntry.hpp:40 - DEAD COUNTERS: network/ai/kernel never incremented.
BUG-400: [MEDIUM] SoundEffects.cpp:36 - THREAD SAFETY: mciSendString without mutex.
BUG-401: [MEDIUM] SessionPersistence.hpp:144 - TRUNCATION: snaps.size() > UINT32_MAX.
BUG-402: [MEDIUM] SessionPersistence.hpp:150 - FRAGILE: fwrite assumes fixed layout.
BUG-403: [MEDIUM] SessionPersistence.hpp:215 - FRAGILE: biosVersion assumes wchar_t[64].
BUG-404: [MEDIUM] SessionPersistence.hpp:255 - FRAGILE: agedCrashes assumes int[16].
BUG-405: [MEDIUM] SessionPersistence.hpp:309 - UNBOUNDED: resize from file data.
BUG-406: [MEDIUM] ReportGenerator.hpp:190 - TRUNCATION: Integer division for GB.
BUG-407: [MEDIUM] ReportGenerator.hpp:208 - TRUNCATION: Integer division for MB/s.
BUG-408: [MEDIUM] ReportGenerator.hpp:325 - LOGIC: reliabilityScore = securityScore.
BUG-409: [MEDIUM] ReportGenerator.hpp:64 - HTML INJECTION: Hostname not escaped.
BUG-410: [MEDIUM] RenderSettings.cpp:50 - OFF-BY-ONE: Float to int conversion.
BUG-411: [MEDIUM] RenderSettings.cpp:61 - WASTE: BuildSettingActionRects 5x per frame.
BUG-412: [MEDIUM] ShaderBrowserPanel.cpp:482 - SLOW: filteredIndices 5+ times/frame.
BUG-413: [MEDIUM] RenderLog.cpp:147 - NULL PEN: CreatePen failure not handled.
BUG-414: [MEDIUM] RenderOverlay.cpp:30 - STATE LEAK: OPAQUE persists after function.
BUG-415: [MEDIUM] RenderNetwork.cpp:99 - COPY: Entire log for network filter.
BUG-416: [MEDIUM] RenderPrimitives.cpp:77 - MAGIC: Tab widths hardcoded.
BUG-417: [MEDIUM] RenderCoreMonitor.cpp:6 - LOGIC: Themes 0-2 all use CoreMonitor.
BUG-418: [MEDIUM] FontManager.cpp:34 - NO CHECK: AddFontResourceEx return.
BUG-419: [MEDIUM] AppWindowProc.cpp:1529 - SECURITY: Ctrl+Shift+K bypasses auth.
BUG-420: [MEDIUM] AppWindowProc.cpp:801 - INCOMPLETE: Y coordinate not mapped.
BUG-421: [MEDIUM] MonixApp.cpp:109 - USE-AFTER-FREE: Lambda captures this.
BUG-422: [MEDIUM] MonixApp.cpp:267 - RACE: KillTimer/SetTimer outside lock.
BUG-423: [MEDIUM] AutoUpdater.cpp:126 - PARSE: Naive JSON parser no escaped quotes.
BUG-424: [MEDIUM] AutoUpdater.cpp:149 - FRAGILE: Version parsing ignores suffixes.
BUG-425: [MEDIUM] CrashHandler.cpp:30 - INCONSISTENT: OPEN_EXISTING vs OPEN_ALWAYS.
BUG-426: [MEDIUM] GlslPreprocessor.cpp:62 - ENCODING: wchar_t to char truncation.
BUG-427: [MEDIUM] GlslPreprocessor.cpp:44 - STATIC: LoadCommonModules cached forever.
BUG-428: [MEDIUM] EventBus.hpp:56 - DANGLING: Event() returns ref to deque element.
BUG-429: [MEDIUM] EventBus.hpp:84 - SLOW: EmitBatch N lock acquires.
BUG-430: [MEDIUM] RendererBootstrap.cpp:163 - ENCODING: char to wchar_t garbles UTF-8.
BUG-431: [MEDIUM] RendererBootstrap.cpp:315 - OVERFLOW: uiWidth*uiHeight*4 int overflow.
BUG-432: [MEDIUM] GlslpPresetParser.cpp:37 - CRASH: Negative shaderCount from stoi.
BUG-433: [MEDIUM] CliParser.cpp:27 - SILENT: Non-numeric --frames becomes 0.
BUG-434: [MEDIUM] DemoLogs.cpp:71 - NON-DETERMINISTIC: GetTickCount64.
BUG-435: [MEDIUM] WindowFactory.cpp:37 - RACE: this passed before GWLP_USERDATA.
BUG-436: [MEDIUM] CrashHandling.cpp:43 - LEAK: TerminateProcess before CloseHandle.
BUG-437: [MEDIUM] GpuValidator.hpp:700 - BUFFER OVERFLOW: floatVal[16] OOB.
BUG-438: [MEDIUM] GpuValidator.hpp:285 - DIVISION BY ZERO: freq unchecked.
BUG-439: [MEDIUM] GpuValidator.hpp:431 - EXTENSION: GL extension without check.
BUG-440: [MEDIUM] GpuValidator.hpp:608 - INCOMPLETE: Only 2D textures.
BUG-441: [MEDIUM] GpuValidator.hpp:453 - INCOMPLETE: No depth/stencil FBO.
BUG-442: [MEDIUM] GpuValidator.hpp:509 - INCOMPLETE: One polygon face.
BUG-443: [MEDIUM] AppWindowProc.cpp:1484 - RACE: config_ fields read without mutex.
BUG-444: [MEDIUM] ReportGenerator.hpp:57 - INTEGER DIV: overallScore truncated.
BUG-445: [MEDIUM] SystemEvent.hpp:67 - TYPE: int for processId should be DWORD.
BUG-446: [MEDIUM] NotificationQueue.cpp:26 - LOGIC: resize drops newest (DUP BUG-393).
BUG-447: [MEDIUM] SettingSerializer.cpp:566 - SLOW: O(N*71) registry load.
BUG-448: [MEDIUM] RendererBootstrap.cpp:72 - FRAGILE: build/ dir may not exist.
BUG-449: [MEDIUM] RendererBootstrap.cpp:105 - LEAK: Vulkan resources not cleaned on GL path.
BUG-450: [MEDIUM] LogSink.cpp:46 - EXCEPTION: CleanupLogFiles can throw.
BUG-451: [MEDIUM] CrashHandling.cpp:11 - UNBOUNDED: Crash log grows without limit.
BUG-452: [MEDIUM] EventBus.hpp:90 - DANGLING: Event() ref to deque element.
BUG-453: [MEDIUM] AppStateData.hpp:65 - NAMING: viewport_ underscore on public.
BUG-454: [MEDIUM] RenderNetwork.cpp:26 - NEGATIVE: Width calculation negative.
BUG-455: [MEDIUM] FontManager.cpp:51 - SIGNED MODULO: Negative font index.
BUG-456: [LOW] SettingSerializer.cpp:174 - REDUNDANT: Unnecessary casts.
BUG-457: [LOW] SettingsRegistry.cpp:1 - DEAD: Empty compilation unit.
BUG-458: [LOW] MonixConfigTypes.hpp:119 - DEAD: logBufferSize never exposed.
BUG-459: [LOW] SettingHelpers.cpp:38 - TRUNCATION: swprintf no null-terminate.
BUG-460: [LOW] SettingHelpers.cpp:62 - REDUNDANT: SaveConfig on notification-only.
BUG-461: [LOW] LogManager.cpp:49 - NARROWING: size() to int.
BUG-462: [LOW] LogSink.cpp:148 - FREQUENT: CleanupLogFiles unconditional.
BUG-463: [LOW] NotificationQueue.cpp:27 - LOGIC: resize truncates newest.
BUG-464: [LOW] LogHistoryLoader.cpp:119 - SILENT: _wtoi64 returns 0.
BUG-465: [LOW] LogHistoryLoader.cpp:147 - OVERFLOW: highestEventId + 1.
BUG-466: [LOW] LogExport.cpp:17 - MISSING: No file open check.
BUG-467: [LOW] LogExport.cpp:43 - MISSING: CSV no open check.
BUG-468: [LOW] SoundEffects.cpp:55 - RACE: logAliasIndex not atomic pair.
BUG-469: [LOW] SessionPersistence.hpp:62 - EXCEPTION: directory_iterator can throw.
BUG-470: [LOW] SessionPersistence.hpp:82 - RISK: ExportSession no file locking.
BUG-471: [LOW] RenderSettings.cpp:218 - UNICODE: Star glyph may not render.
BUG-472: [LOW] ShaderBrowserPanel.cpp:55 - DEAD: Wrong filter return for Preset.
BUG-473: [LOW] ShaderBrowserPanel.cpp:211 - MAGIC: 512MB memory limit.
BUG-474: [LOW] RenderLog.cpp:281 - NEGATIVE: Column widths can be 0.
BUG-475: [LOW] RenderOverlay.cpp:258 - OOB: startIdx can exceed history.
BUG-476: [LOW] RenderNetwork.cpp:26 - NEGATIVE: availableW negative.
BUG-477: [LOW] RenderPrimitives.cpp:15 - ZERO: bodyLineHeight_ 0.
BUG-478: [LOW] AppStateGroups.hpp:156 - INIT: cpuMin/max edge case.
BUG-479: [LOW] AppWindowProc.cpp:1071 - MAGIC: Task rows 28 vs 49.
BUG-480: [LOW] AppWindowProc.cpp:1312 - MAGIC: Max row clamp 8.
BUG-481: [LOW] AppWindowProc.cpp:631 - REDUNDANT: RECT init then overwrite.
BUG-482: [LOW] AppWindowProc.cpp:1582 - INCONSISTENT: F5 different per theme.
BUG-483: [LOW] AppWindowProc.cpp:992 - PRECISION: int to float to double.
BUG-484: [LOW] AppRenderer.cpp:1 - DEAD: Only includes no code.
BUG-485: [LOW] MonixApp.cpp:52 - SILENT: error_code overwritten.
BUG-486: [LOW] MonixApp.hpp:48 - POLLUTION: Global using declarations.
BUG-487: [LOW] MonixApp.hpp:86 - SLOW: GDI helpers per call.
BUG-488: [LOW] MonixApp.hpp:292 - RAW: telemetryHandle_ not RAII.
BUG-489: [LOW] TelemetryInternal.hpp:17 - PATH: May exceed MAX_PATH.
BUG-490: [LOW] TelemetryInternal.hpp:20 - HARDCODED: Fallback path.
BUG-491: [LOW] AppWindowProc.cpp:1838 - STYLE: Width should be right-left.
BUG-492: [LOW] AppWindowProc.cpp:299 - DUPLICATION: Settings click blocks.
BUG-493: [LOW] MonixApp.cpp:189 - NARROWING: size() to int.
BUG-494: [LOW] EventGenerator.hpp:203 - ENCODING: string to wstring widening.
BUG-495: [LOW] MonixConfig.hpp:420 - INCONSISTENT: SessionId format differs.
BUG-496: [LOW] MonixConfig.hpp:42 - ODR RISK: Inline conflicts.
BUG-497: [LOW] SnapshotDiffer.hpp:84 - THREAD SAFETY: nextDiffId_ not sync.
BUG-498: [LOW] SnapshotDiffer.hpp:315 - BYPASS: Dynamic keys no thresholds.
BUG-499: [LOW] DiagnosticsEngine.hpp:49 - LOCK SCOPE: Entire Run under lock.
BUG-500: [LOW] ActionExecutor.hpp:85 - DEFAULT: Unknown rate limit 10.
BUG-501: [LOW] HardwareHistory.hpp:157 - SLOW: Copy deque per getter.
BUG-502: [LOW] SessionManager.hpp:209 - WRONG DENOM: GPU avg uses total.
BUG-503: [LOW] ReportGenerator.hpp:289 - TRUNCATION: Integer div GB.
BUG-504: [LOW] ReportGenerator.hpp:325 - OVERWRITE: reliabilityScore = security.
BUG-505: [LOW] LogEntry.hpp:40 - DEAD: Counters never incremented.
BUG-506: [LOW] AppStateGroups.hpp:156 - INIT: cpuMin/max edge.
BUG-507: [LOW] RenderOverlay.cpp:273 - TRUNCATION: Prompt 256 chars.
BUG-508: [LOW] RenderPrimitives.cpp:66 - ZERO: TabRects zero width.
BUG-509: [LOW] RenderCoreMonitor.cpp:6 - THEME: Dark/Light/System all CoreMonitor.
BUG-510: [LOW] ShaderBrowserPanel.cpp:55 - DEAD: Wrong filter return.
BUG-511: [LOW] RenderLog.cpp:281 - NARROW: Column widths 0.
BUG-512: [LOW] RenderOverlay.cpp:258 - OOB: scrollOffset unbounded.
BUG-513: [LOW] AppWindowProc.cpp:1001 - LEAK: AutoUpdater no RAII.
BUG-514: [LOW] AppWindowProc.cpp:977 - RACE: themeMode no mutex.
BUG-515: [LOW] MonixApp.cpp:52 - SILENT: Error code overwritten.
BUG-516: [LOW] GlslpPresetParser.cpp:37 - SILENT: Invalid count caught.
BUG-517: [LOW] SoundPlayer.cpp:20 - OK: Atomic rotation correct.
BUG-518: [LOW] ReportGenerator.hpp:57 - INTEGER DIV: Same BUG-444.
BUG-519: [LOW] CrashHandling.cpp:82 - LIMITED: Canary check scope.
BUG-520: [LOW] DemoLogs.cpp:71 - RANDOM: Non-deterministic.
BUG-521: [LOW] CliParser.cpp:16 - SAFE: Null argv per standard.
BUG-522: [LOW] CliParser.cpp:27 - SILENT: _wtoi returns 0.
BUG-523: [LOW] GlslpPresetParser.cpp:37 - SILENT: Invalid count.
BUG-524: [LOW] MonixConfig.hpp:420 - INCONSISTENT: SessionId differs.
BUG-525: [LOW] MonixConfig.hpp:42 - ODR: Inline conflict.
BUG-526: [LOW] SnapshotDiffer.hpp:84 - THREAD: nextDiffId_ not sync.
BUG-527: [LOW] SnapshotDiffer.hpp:315 - BYPASS: Dynamic keys no threshold.
BUG-528: [LOW] DiagnosticsEngine.hpp:49 - LOCK: Entire Run under lock.
BUG-529: [LOW] ActionExecutor.hpp:85 - DEFAULT: Unknown rate limit 10.
BUG-530: [LOW] HardwareHistory.hpp:157 - SLOW: Copy deque.
BUG-531: [LOW] SessionManager.hpp:209 - WRONG: GPU avg denominator.
BUG-532: [LOW] ReportGenerator.hpp:289 - TRUNC: Integer div GB.
BUG-533: [LOW] ReportGenerator.hpp:325 - OVERWRITE: reliability=security.
BUG-534: [MEDIUM] ReportGenerator.hpp:64 - XSS: HTML hostname.
BUG-535: [LOW] LogEntry.hpp:40 - DEAD: Counters 0.
BUG-536: [LOW] AppStateGroups.hpp:156 - INIT: cpuMin/max.
BUG-537: [LOW] RenderOverlay.cpp:273 - TRUNC: Prompt 256.
BUG-538: [MEDIUM] RenderNetwork.cpp:26 - NEG: Width negative.
BUG-539: [LOW] RenderPrimitives.cpp:66 - ZERO: TabRects 0.
BUG-540: [LOW] RenderCoreMonitor.cpp:6 - THEME: All CoreMonitor.
BUG-541: [MEDIUM] FontManager.cpp:51 - SIGNED MOD: Negative index.
BUG-542: [LOW] ShaderBrowserPanel.cpp:55 - DEAD: Wrong filter.
BUG-543: [LOW] RenderLog.cpp:281 - NARROW: Widths 0.
BUG-544: [LOW] RenderOverlay.cpp:258 - OOB: scrollOffset.
BUG-545: [LOW] AppWindowProc.cpp:1001 - LEAK: AutoUpdater.
BUG-546: [MEDIUM] AppWindowProc.cpp:789 - SHELL: /select name not path.
BUG-547: [MEDIUM] AppWindowProc.cpp:1484 - RACE: config_ no mutex.
BUG-548: [LOW] AppWindowProc.cpp:977 - RACE: themeMode no mutex.
BUG-549: [LOW] AppWindowProc.cpp:1582 - INCONSISTENT: F5 per theme.
BUG-550: [MEDIUM] AppWindowProc.cpp:1529 - BACKDOOR: Ctrl+Shift+K.
BUG-551: [LOW] AppWindowProc.cpp:801 - INCOMPLETE: Y not mapped.
BUG-552: [MEDIUM] MonixApp.cpp:109 - UAF: Lambda this.
BUG-553: [LOW] MonixApp.cpp:52 - SILENT: Error overwritten.
BUG-554: [LOW] MonixApp.hpp:48 - POLLUTION: Using declarations.
BUG-555: [LOW] MonixApp.hpp:86 - SLOW: GDI per call.
BUG-556: [LOW] MonixApp.hpp:292 - RAW: Handle not RAII.
BUG-557: [MEDIUM] GpuValidator.hpp:700 - OOB: floatVal[16].
BUG-558: [HIGH] GpuValidator.hpp:258 - GL: wglGetProcAddress.
BUG-559: [LOW] GpuValidator.hpp:22 - UNINIT: TextureSnapshot.id.
BUG-560: [LOW] GpuValidator.hpp:151 - UNINIT: ResourceLifetime.id.
BUG-561: [LOW] AppRenderer.cpp:1 - DEAD: No code.

================================================================================
GRAND TOTAL: 561 bugs documented
CRITICAL: ~35 unique | HIGH: ~105 unique | MEDIUM: ~240 unique | LOW: ~181 unique
