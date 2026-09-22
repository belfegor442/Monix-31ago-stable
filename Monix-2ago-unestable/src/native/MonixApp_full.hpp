#pragma once

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN

#include <winsock2.h>
#include <ws2tcpip.h>

#include <windows.h>
#include <windowsx.h>

#include "vulkan_renderer.h"
#include "render_backend.h"
#include "renderer_vk/api/ShaderRenderer.hpp"
#include "renderer_vk/opengl/GlBackend.hpp"

#include <mmsystem.h>
#include <shellscalingapi.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <iptypes.h>
#include <netioapi.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <wintrust.h>
#include <softpub.h>
#include <shlobj.h>
#include <shellapi.h>
#include <commdlg.h>
#include <wincrypt.h>
#include <powrprof.h>
#include <pdh.h>
#include <unordered_map>
#include <comdef.h>
#include <Wbemidl.h>
#include <gdiplus.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <iomanip>
#include <string>
#include <thread>
#include <vector>


#pragma comment(lib, "Shcore.lib")
#pragma comment(lib, "Winmm.lib")
#pragma comment(lib, "pdh.lib")
#pragma comment(lib, "wbemuuid.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "gdiplus.lib")

#include "login/AuthManager.hpp"
#include "login/MonixKernel.hpp"
#include "login/KernelDisplay.hpp"
#include "sensors/sensors.h"
#include "ui/shaders/ShaderBrowserPanel.hpp"
#include "settings/SettingsRegistry.hpp"
#include "core/TextUtils.hpp"
#include "telemetry/Snapshot.hpp"
#include "telemetry/Collectors.hpp"
#include "logging/LogEntry.hpp"
#include "ui/AppState.hpp"
#include "ui/CoreMonitorTheme.hpp"
#include "ui/Win98Theme.hpp"
#include "config/MonixConfig.hpp"

#include "core/MonixCore.hpp"
#include "ui/screens/Screen.hpp"
#include "ui/screens/DashboardScreen.hpp"
#include "ui/screens/HardwareScreen.hpp"
#include "ui/screens/NetworkScreen.hpp"
#include "ui/screens/ProcessScreen.hpp"
#include "ui/screens/SessionScreen.hpp"
#include "ui/screens/TimelineScreen.hpp"
#include "ui/screens/DiagnosticsScreen.hpp"
#include "core/snapshot/SnapshotAdapter.hpp"

using namespace monix;

constexpr UINT_PTR kFrameTimerId = 1;
constexpr UINT WM_MONIX_UPDATE = WM_APP + 1;
constexpr int kMainIconResourceId = 101;
constexpr int kWindowMinWidth = 1320;
constexpr int kWindowMinHeight = 840;
constexpr int kTaskMenuWidth = 320;
constexpr int kTaskMenuItemHeight = 38;
constexpr int kNotificationWidth = 370;
constexpr int kNotificationHeight = 82;

#include "runtime_state.h"
#include "Win32RAII.hpp"


struct OpenGlState {
  bool available = false;
  bool functionsLoaded = false;
  HWND hwnd = nullptr;
  HDC dc = nullptr;
  HGLRC rc = nullptr;
  // Vulkan renderer
  VulkanRenderer vk;
  bool vkAvailable = false;
  bool vkFailed = false;
  // Vulkan shader preset renderer
  std::unique_ptr<monix::renderer_vk::ShaderRenderer> shaderRenderer;
  bool presetLoaded = false;
  // OpenGL backend for GLSL presets (.glslp)
  monix::renderer_vk::GlBackend glBackend;
  bool glPresetActive = false;
  HDC uiDc = nullptr;
  HBITMAP uiBitmap = nullptr;
  HGDIOBJ oldUiBitmap = nullptr;
  void* uiPixels = nullptr;
  int uiWidth = 0;
  int uiHeight = 0;
  std::uint64_t frameCount = 0;
  float elapsedTime = 0.0f;
  std::wstring vendor = L"Unavailable";
  std::wstring renderer = L"Unavailable";
  std::wstring version = L"Unavailable";
  std::wstring status = L"Pending";
  int debugViewMode = 0;
  int debugPassIndex = 0;
  bool screenshotRequested = false;
  int screenshotWidth = 0;
  int screenshotHeight = 0;
};

struct AppState {
  Tab activeTab = Tab::Log;
  int coreMonitorMenuIndex = 0;
  Snapshot snapshot;
  std::unique_ptr<Snapshot> previousSnapshot;
  bool hasPreviousSnapshot = false;
  std::vector<LogEntry> logs;
  SessionCounters counters;
  bool initialized = false;
  int sampleCount = 0;
  int logScroll = 0;
  int taskScroll = 0;
  int selectedTaskIndex = 0;
  int trackedPid = 0;
  std::wstring sessionId;
  std::uint64_t nextEventId = 1;
  std::wstring scramHeadline = L"Passive analysis engine waiting for telemetry.";
  std::wstring scramInsight = L"No anomalies detected yet.";
  std::vector<std::wstring> scramDiagnostics;
  int scramRiskScore = 12;
  std::vector<double> cpuHistory;
  std::vector<double> ramHistory;
  std::vector<double> gpuHistory;
  std::vector<double> netUploadHistory;
  std::vector<double> netHistory;
  std::vector<double> latencyHistory;
  std::vector<double> logWarnHistory;
  std::vector<double> logErrHistory;
  std::vector<double> logCritHistory;
  std::vector<double> logKernelHistory;
  std::vector<double> logNetHistory;
  std::map<int, std::wstring> knownProcesses;
  std::map<int, int> processSeenCount;
  std::map<int, int> processGoneCount;
  bool processEventsInitialized = false;
  double prevScramRisk = 0.0;
  double smoothedScramRisk = 8.0;
  int scramSeverityHold = 0;
  int scramCurrentSeverity = 0;
  int scramErrorHold = 0;
  int previousHandleCount = 0;
  std::map<std::wstring, int> knownFlowCounts;
  std::map<std::wstring, ULONGLONG> flowFirstDeltaMs;
  std::map<std::wstring, int> flowBurstStart;
  std::map<std::wstring, int> flowBurstEnd;
  std::vector<int> pingRttSamples;
  double pingJitterStddev = 0.0;
  std::vector<NotificationItem> notifications;
  std::wstring toastMessage;
  ULONGLONG toastUntilMs = 0;
  IntroState intro;
  ContextMenuState taskMenu;
  int selectedSettingIndex = 0;
  int currentShaderIndex = 0;
  monix::renderer_vk::ShaderBrowserPanelState shaderBrowser;
  std::wstring shaderSearchText;
  bool shaderSearchFocused = false;
  bool shaderShowFavoritesOnly = false;
  int currentFontIndex = 0;
  LogFilter activeLogFilter = LogFilter::All;
  bool livePaused = false;
  bool loggedIn = false;
  RECT viewport_ { 0, 0, 0, 0 };
  bool clickDebugMode = false;
  POINT clickDebugWnd { -1, -1 };
  POINT clickDebugBmp { -1, -1 };
  ULONGLONG clickDebugMs = 0;
  UpdateState updateState;
};


class MonixApp {
 public:
  MonixApp();
  ~MonixApp();

  int Run(HINSTANCE instance, int showCommand);
  void SetTestMode() { testMode_ = true; }
  void SetParityMode(bool capture, bool compare, const std::wstring& refDir) {
    parityCapture_ = capture;
    parityCompare_ = compare;
    parityRefDir_ = refDir;
  }
  void SetRuntimeStateMode(bool enabled, const std::wstring& retroarchSnap) {
    runtimeStateEnabled_ = enabled;
    retroarchSnapshotPath_ = retroarchSnap;
  }
  void SetRegressionTestMode(bool enabled, const std::wstring& presetsDir, int frames) {
    regressionTestMode_ = enabled;
    regressionPresetsDir_ = presetsDir;
    regressionFrames_ = frames;
  }

 private:
  static LRESULT CALLBACK StaticWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
  LRESULT WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

  bool CreateMainWindow(HINSTANCE instance, int showCommand);
  bool InitializeOpenGlBootstrap();
  void ShutdownOpenGlBootstrap();
  void LoadConfig(bool logEvent);
  void SaveConfig() const;
  void WriteDefaultConfigIfMissing() const;
  void LoadRuntimeAssets();
  void SwitchFont(int direction);
  void LoadRecentLogHistory();
  void CreateUiFonts();
  void DestroyUiFonts();
  void MeasureFontMetrics();
  bool EnsureOpenGlUiSurface(int width, int height);
  void DestroyOpenGlUiSurface();
  void DestroyOpenGlResources();
  bool RenderOpenGlFrame(const RECT& clientRect);
  void SetFrameTimer();
  void FlushLogQueues(bool force);
  void CleanupLogFiles();
  void QueueNotification(const LogEntry& entry);
  void PlayAlertSound(LogLevel level);
  void PlayLogSound();
  void PlayClickSound();
  void AppendHistoryPoint(const Snapshot& snapshot);
  void ExportLogsJson() const;
  void ExportLogsCsv() const;
  std::filesystem::path ResolveLogFilePath(const std::wstring& extension) const;

  void StartTelemetry();
  void StopTelemetry();
public:
  void TelemetryLoop();
private:
  Snapshot PollSnapshot();
  Snapshot PollSnapshotWithState(std::unique_ptr<Snapshot> prevSnap, int sampleCount);
  std::vector<ProcessInfo> BuildFallbackProcesses(const Snapshot& snapshot);
  std::string RunProcessCapture(const std::wstring& commandLine) const;
  void ConsumeSnapshot(Snapshot snapshot);
  void PushLog(
    std::wstring domain,
    std::wstring severity,
    std::wstring message,
    ColorRole color,
    std::wstring module = L"core",
    std::wstring service = L"monix",
    std::wstring metadata = L""
  );
  void IncrementCounter(ColorRole color);
  void UpdateScramSummary(const Snapshot& snapshot);
  void SeedReferenceState();
  void RequestRefresh();
  void SetToast(const std::wstring& message);
  void TrimHistoryBuffers();
  SettingMutation AdjustSetting(SettingId id, int direction);
  void CommitSettingMutation(const SettingMutation& mutation);
  std::wstring SettingLabel(SettingId id) const;
  std::wstring SettingValueText(SettingId id) const;
  std::vector<SettingActionRect> BuildSettingActionRects(const RECT& clientRect) const;
  bool HandleSettingsClick(const RECT& clientRect, POINT point);
  bool HandleSettingsKey(WPARAM key);

  bool HitTestTabs(const RECT& clientRect, POINT point, Tab& tab) const;
  int HitTestTaskRow(const RECT& clientRect, POINT point) const;
  void OpenTaskMenu(const RECT& clientRect, POINT point, int processIndex);
  bool HandleTaskMenuClick(POINT point);
  void ExecuteTaskMenuAction(int itemIndex);
  void SpawnDemoLogs();
  void CopyToClipboard(const std::wstring& text) const;
  bool ApplyPriorityToProcess(int pid, DWORD priorityClass);
  bool TerminateProcessById(int pid);
  void TickAnimations(const RECT& clientRect);
  void ComputeViewport(const RECT& client);
  POINT MapToViewport(POINT pt) const;
  void ComputeIntroLogoMetrics(const RECT& clientRect, int& cellW, int& cellH, int& logoWidth, int& logoHeight, int& maxColumns) const;

  void Render(HDC dc, const RECT& clientRect);
  void RenderCoreMonitorTheme(HDC dc, const RECT& clientRect);
  void RenderWin98Theme(HDC dc, const RECT& clientRect);
  bool IsCoreMonitorThemeActive() const;
  bool IsWin98ThemeActive() const;
  void DrawBackground(HDC dc, const RECT& clientRect);
  void DrawSparkline(HDC dc, const RECT& rect, const std::vector<double>& values, double maxValue, ColorRole color) const;
  void DrawTabs(HDC dc, const RECT& clientRect);
  void DrawFooter(HDC dc, const RECT& clientRect);
  void DrawToast(HDC dc, const RECT& clientRect);
  void DrawClickDebug(HDC dc, const RECT& clientRect);
  void DrawNotifications(HDC dc, const RECT& clientRect);
  void DrawIntro(HDC dc, const RECT& clientRect);
  void DrawPanel(HDC dc, const RECT& rect, const std::wstring& title, ColorRole accent, HFONT titleFont) const;
  void DrawTextRect(HDC dc, const RECT& rect, const std::wstring& text, ColorRole color, HFONT font, UINT format) const;
  void DrawTextLine(HDC dc, int x, int y, int width, const std::wstring& text, ColorRole color, HFONT font, UINT format = 0) const;
  void DrawProgressBar(HDC dc, const RECT& rect, double pct, ColorRole accent) const;
  void DrawLogView(HDC dc, const RECT& clientRect);
  void DrawLogToolbar(HDC dc, const RECT& clientRect);
  void DrawLogFilterBadges(HDC dc, const RECT& clientRect);
  void DrawLogColumnHeaders(HDC dc, const RECT& logArea);
  void DrawLogSidebar(HDC dc, const RECT& sidebarRect);
  bool HitTestLogToolbar(const RECT& clientRect, POINT point);
  bool HitTestLogFilters(const RECT& clientRect, POINT point);
  std::array<RECT, 6> LogFilterRects(const RECT& clientRect) const;
  LogToolbarRect LogToolbarRects(const RECT& clientRect) const;
  int CountFilteredLogs() const;
  void DrawTasksView(HDC dc, const RECT& clientRect);
  void DrawHardwareView(HDC dc, const RECT& clientRect);
  void DrawNetworkView(HDC dc, const RECT& clientRect);
  void DrawScramView(HDC dc, const RECT& clientRect);
  void DrawSettingsView(HDC dc, const RECT& clientRect);
  void DrawTaskContextMenu(HDC dc) const;
  RECT ContentRect(const RECT& clientRect) const;
  std::array<RECT, 6> TabRects(const RECT& clientRect) const;
  std::wstring ComposeLogLine(const LogEntry& entry) const;
  int VisibleLogLines(const RECT& logRect) const;
  int VisibleTaskRows(const RECT& tableRect) const;

  HWND hwnd_ = nullptr;
  winraii::GdiIcon largeIcon_;
  winraii::GdiIcon smallIcon_;
  winraii::GdiFont tabFont_;
  winraii::GdiFont bodyFont_;
  winraii::GdiFont smallFont_;
  winraii::GdiFont titleFont_;
  winraii::GdiFont logFont_;
  winraii::GdiFont logoFont_;
  int bodyLineHeight_ = 32;
  int smallLineHeight_ = 24;
  int logLineHeight_ = 28;
  int logoLineHeight_ = 34;
  HINSTANCE instance_ = nullptr;
  Monix::Security::AuthManager auth_;
  Monix::Kernel::MonixKernel kernel_;
  Monix::Kernel::KernelDisplay kernelDisplay_;
  std::unique_ptr<monix::renderer_vk::ShaderLibrary> shaderLibrary_;
  std::unique_ptr<monix::renderer_vk::ShaderRuntime> shaderRuntime_;
  std::unique_ptr<monix::renderer_vk::ShaderLibraryCompiler> shaderCompiler_;
  std::unique_ptr<monix::renderer_vk::ShaderBrowserPanel> shaderBrowserPanel_;
  monix::renderer_vk::TransactionalShaderState txState_;
  int dpiScale_ = 96;
  AppPaths paths_;
  Config config_;
  std::wstring fontFace_ = L"Terminal";
  bool privateFontLoaded_ = false;
  ULONGLONG lastLogFlushAtMs_ = 0;
  ULONGLONG lastRetentionSweepAtMs_ = 0;
  std::vector<std::wstring> pendingPlainLogs_;
  std::vector<std::wstring> pendingJsonLogs_;
  std::atomic<bool> running_ = false;
  std::atomic<bool> refreshRequested_ = false;
  bool testMode_ = false;
  bool parityCapture_ = false;
  bool parityCompare_ = false;
  std::wstring parityRefDir_;
  bool runtimeStateEnabled_ = false;
  std::wstring retroarchSnapshotPath_;
  bool regressionTestMode_ = false;
  std::wstring regressionPresetsDir_;
  int regressionFrames_ = 3;
  winraii::ThreadHandle telemetryHandle_;
  OpenGlState openGl_;
  ULONG_PTR gdiplusToken_ = 0;
  monix::ui::Win98ThemeFonts win98Fonts_;
  monix::ui::Win98Assets win98Assets_;
  bool win98AssetsLoaded_ = false;
  int win98SettingsCategory_ = 0;
  int win98SelectedTaskPid_ = 0;
  int currentBorderIndex_ = 0;
  LARGE_INTEGER qpcFrequency_ {};
  LARGE_INTEGER lastNativeSampleQpc_ {};
  bool nativeBaselineReady_ = false;
  std::uint64_t lastSystemIdleTime_ = 0;
  std::uint64_t lastSystemKernelTime_ = 0;
  std::uint64_t lastSystemUserTime_ = 0;
  std::uint64_t lastNetworkInBytes_ = 0;
  std::uint64_t lastNetworkOutBytes_ = 0;
  std::uint64_t lastDiskReadBytes_ = 0;
  std::uint64_t lastDiskWriteBytes_ = 0;
  std::map<int, NativeProcessSample> previousProcessSamples_;
  CpuInfo cpuBaseline_ = {};
  bool cpuBaselineCaptured_ = false;
  uint64_t cpuBaseTscPerSec_ = 0;
  uint64_t prevCpuTsc_ = 0;
  uint64_t lastPageFaultCount_ = 0;
  uint64_t lastDiskReadBytesPerSec_ = 0;
  uint64_t lastDiskWriteBytesPerSec_ = 0;
  uint64_t lastDiskReadIops_ = 0;
  uint64_t lastDiskWriteIops_ = 0;
  CpuTimes prevCpuTimes_ = {};
  bool cpuTimesInitialized_ = false;
  std::set<std::wstring> prevNetAdapterAddresses_;
  std::set<std::wstring> prevNetAdapterGateways_;
  std::set<DWORD> prevNetAdapterSpeeds_;
  std::set<DWORD> prevNetAdapterOperStatuses_;
  std::set<DWORD> prevNetAdapterTypes_;
  uint64_t prevRouteTableHash_ = 0;
  int prevProxyEnabled_ = -1;
  std::wstring prevProxyServer_;
  uint64_t prevTotalContextSwitches_ = 0;
  uint64_t prevTotalInterruptCount_ = 0;
  uint64_t prevTotalDpcCount_ = 0;
  uint64_t prevTotalIsrCount_ = 0;
  int prevSuspendedThreadCount_ = 0;
  int prevReadyThreadCount_ = 0;
  std::set<std::wstring> prevDriverNames_;
  unsigned long long prevTotalHandles_ = 0;
  unsigned long long prevTotalObjects_ = 0;
  unsigned long long prevPageFaultsDelta_ = 0;
  unsigned long long prevIoReadBytesDelta_ = 0;
  unsigned long long prevIoWriteBytesDelta_ = 0;
  unsigned long long prevSystemTime100ns_ = 0;
  int prevSessionCount_ = 0;
  int prevSelfSignatureValid_ = -1;
  int prevSelfHashVerified_ = -1;
  int prevUnsignedDriverCount_ = 0;
  int prevSuspiciousScriptHosts_ = 0;
  int prevUacConsentProcesses_ = 0;
  int prevLsassAccessCount_ = 0;
  int prevDebugPortActive_ = 0;
  int prevHookModulesDetected_ = 0;
  int prevPeHeaderTamper_ = 0;
  int prevScheduledTaskCount_ = 0;
  std::set<std::wstring> prevUnsignedDriverNames_;
  std::set<std::wstring> prevSuspiciousModules_;
  int prevAcLineStatus_ = -1;
  int prevBatteryFlag_ = -1;
  int prevBatteryLifePercent_ = -1;
  long long prevBatteryLifeTimeSec_ = -1;
  int prevBatteryChargeRate_ = 0;
  int prevBatteryChargeState_ = 0;
  int prevBatteryWearLevel_ = -1;
  int prevBatteryCycleCount_ = -1;
  int prevBatteryTemperature_ = -1;
  int prevPowerPlanIndex_ = -1;
  int prevPowerSaverActive_ = 0;
  int prevHighPerfActive_ = 0;
  int prevIdlePowerDrawHigh_ = 0;
  double prevCpuCoreTempC_ = 0.0;
  double prevCpuCoreTempMax_ = 0.0;
  double prevMotherboardTempC_ = 0.0;
  double prevVrmTempC_ = 0.0;
  double prevAmbientTempC_ = 0.0;
  int prevCpuThrottling_ = 0;
  int prevFanCount_ = 0;
  std::vector<int> prevFanSpeeds_;
  int prevPumpSpeed_ = 0;
  int prevThermalSensorCount_ = 0;
  int prevThermalSensorFailures_ = 0;
  double heatSoakBaseline_ = 0.0;
  double prevVoltage12V_ = 0.0;
  double prevVoltage5V_ = 0.0;
  double prevVoltage33V_ = 0.0;
  double prevVoltageVcore_ = 0.0;
  int prevTpmPresent_ = 0;
  int prevTpmReady_ = 0;
  int prevCmosBatteryOk_ = 1;
  int prevSensorPollFailures_ = 0;
  int prevFsSystem32FileCount_ = 0;
  int prevFsSystem32HiddenCount_ = 0;
  int prevFsSystem32SystemCount_ = 0;
  int prevFsDriversFileCount_ = 0;
  int prevFsDriversHiddenCount_ = 0;
  int prevFsRecycleBinContentCount_ = 0;
  int prevFsProgramFilesCount_ = 0;
  int prevFsVolumeDirtyBit_ = 0;
  std::wstring prevFsVolumeLabel_;
  int prevFsReparsePointCount_ = 0;
  int prevFsSparseFileCount_ = 0;
  int prevFsAdsWithDataCount_ = 0;
  int prevFsCorruptionWarnings_ = 0;
  int prevFsChkdskPending_ = 0;
  int prevRegKeyCountRun_ = 0;
  int prevRegValueCountRun_ = 0;
  unsigned long prevRegHashRun_ = 0;
  int prevRegKeyCountRunOnce_ = 0;
  int prevRegValueCountRunOnce_ = 0;
  unsigned long prevRegHashRunOnce_ = 0;
  int prevRegKeyCountShell_ = 0;
  int prevRegValueCountShell_ = 0;
  unsigned long prevRegHashShell_ = 0;
  int prevRegKeyCountPolicies_ = 0;
  int prevRegValueCountPolicies_ = 0;
  unsigned long prevRegHashPolicies_ = 0;
  int prevRegKeyCountServices_ = 0;
  int prevRegValueCountServices_ = 0;
  unsigned long prevRegHashServices_ = 0;
  int prevRegKeyCountDrivers_ = 0;
  int prevRegValueCountDrivers_ = 0;
  unsigned long prevRegHashDrivers_ = 0;
  int prevRegKeyCountFirewall_ = 0;
  int prevRegValueCountFirewall_ = 0;
  unsigned long prevRegHashFirewall_ = 0;
  int prevRegKeyCountUac_ = 0;
  int prevRegValueCountUac_ = 0;
  unsigned long prevRegHashUac_ = 0;
  int prevRegKeyCountTaskSched_ = 0;
  int prevRegValueCountTaskSched_ = 0;
  unsigned long prevRegHashTaskSched_ = 0;
  int prevRegKeyCountCom_ = 0;
  int prevRegValueCountCom_ = 0;
  unsigned long prevRegHashCom_ = 0;
  int prevRegKeyCountTelemetry_ = 0;
  int prevRegValueCountTelemetry_ = 0;
  unsigned long prevRegHashTelemetry_ = 0;
  int prevRegKeyCountAudit_ = 0;
  int prevRegValueCountAudit_ = 0;
  unsigned long prevRegHashAudit_ = 0;
  int prevRegKeyCountEnv_ = 0;
  int prevRegValueCountEnv_ = 0;
  unsigned long prevRegHashEnv_ = 0;
  int prevRegKeyCountPath_ = 0;
  int prevRegValueCountPath_ = 0;
  unsigned long prevRegHashPath_ = 0;
  int prevRegKeyCountAppAssoc_ = 0;
  int prevRegValueCountAppAssoc_ = 0;
  unsigned long prevRegHashAppAssoc_ = 0;
  int prevRegKeyCountShellExt_ = 0;
  int prevRegValueCountShellExt_ = 0;
  unsigned long prevRegHashShellExt_ = 0;
  int prevRegKeyCountDefApp_ = 0;
  int prevRegValueCountDefApp_ = 0;
  unsigned long prevRegHashDefApp_ = 0;
  int prevRegKeyCountFileAssoc_ = 0;
  int prevRegValueCountFileAssoc_ = 0;
  unsigned long prevRegHashFileAssoc_ = 0;
  int prevRegKeyCountConfigFile_ = 0;
  int prevRegValueCountConfigFile_ = 0;
  unsigned long prevRegHashConfigFile_ = 0;
  int prevStartupFolderCount_ = 0;
  int prevEnvVarCount_ = 0;
  unsigned long prevRegHashEnvPath_ = 0;
  int prevAudioOutputDeviceCount_ = 0;
  int prevAudioInputDeviceCount_ = 0;
  int prevAudioMixerCount_ = 0;
  DWORD prevAudioMasterVolume_ = 0;
  int prevAudioMasterMuted_ = 0;
  DWORD prevAudioMasterVolumeLeft_ = 0;
  DWORD prevAudioMasterVolumeRight_ = 0;
  int prevAudioSampleRate_ = 0;
  int prevAudioBitsPerSample_ = 0;
  int prevAudioChannels_ = 0;
  int prevAudioWaveOutOpen_ = 0;
  int prevAudioWaveInOpen_ = 0;
  int prevAudioServiceRunning_ = 1;
  int prevAudioMicMuted_ = 0;
  int prevAudioSystemMuted_ = 0;
  int prevAudioHeadphoneJack_ = -1;
  int prevAudioSpatialization_ = 0;
  int prevAudioPlaybackActive_ = 0;
  int prevAudioRecordingActive_ = 0;
  unsigned long prevAudioDeviceHash_ = 0;
  unsigned long prevAudioFormatHash_ = 0;
  int prevAudioLatencyMs_ = 0;
  int prevAudioCodecEvents_ = 0;
  int prevAudioDecoderErrors_ = 0;
  int prevSehExceptionCount_ = 0;
  int prevUnhandledExceptionCount_ = 0;
  int prevAccessViolationCount_ = 0;
  int prevHeapCorruptionDetected_ = 0;
  int prevAssertionFailureCount_ = 0;
  int prevStackOverflowCount_ = 0;
  int prevDeadlockRecoveryCount_ = 0;
  int prevProcessRestartCount_ = 0;
  int prevModuleReloadCount_ = 0;
  int prevUiFreezeDetected_ = 0;
  int prevHangDetected_ = 0;
  int prevTimeoutExceeded_ = 0;
  int prevRetryStormDetected_ = 0;
  int prevBackoffEscalation_ = 0;
  int prevCircuitBreakerOpen_ = 0;
  int prevCircuitBreakerClose_ = 0;
  int prevFallbackModeEntry_ = 0;
  int prevFallbackModeExit_ = 0;
  int prevConfigRollbackDetected_ = 0;
  int prevSafeModeActive_ = -1;
  int prevTelemetryDropDetected_ = 0;
  int prevWatchdogResetDetected_ = 0;
  int prevServiceRecoveryAction_ = 0;
  int prevCrashEventsToday_ = 0;
  int prevExceptionLogCount_ = 0;
  unsigned long prevProcessHash_ = 0;
  unsigned long prevModuleHash_ = 0;
  int prevMainThreadResponsive_ = 1;
  int prevUiResponsivenessMs_ = 0;
  int prevThreadHealthOk_ = 1;
  mutable std::recursive_mutex stateMutex_;
  AppState state_;
  // New core engine
  monix::MonixCore core_;
  monix::ScramEngine scram_;
  // UI screens
  monix::DashboardScreen screenDashboard_;
  monix::HardwareScreen screenHardware_;
  monix::NetworkScreen screenNetwork_;
  monix::ProcessScreen screenProcess_;
  monix::SessionScreen screenSession_;
  monix::TimelineScreen screenTimeline_;
  monix::DiagnosticsScreen screenDiagnostics_;
  int activeScreen_ = 0;
};

