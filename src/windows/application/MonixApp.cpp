#include "MonixApp.hpp"
#include "crash/CrashHandler.hpp"

#include "app/bootstrap/AppConstants.hpp"
#include "config/MonixConfig.hpp"
#include "core/TextUtils.hpp"
#include "settings/SettingGroups.hpp"
#include "scram/rules/CpuPressureRule.hpp"
#include "scram/rules/RamExhaustionRule.hpp"
#include "scram/rules/ThermalDriftRule.hpp"
#include "scram/rules/GpuUtilizationRule.hpp"
#include "scram/rules/GpuVramRule.hpp"
#include "scram/rules/GpuDriverRule.hpp"
#include "scram/rules/GpuThermalPowerFanRule.hpp"
#include "scram/rules/TdrStabilityRule.hpp"
#include "scram/rules/CpuIdentityRule.hpp"
#include "scram/rules/MemorySubsystemRule.hpp"
#include "scram/rules/NetworkTopologyRule.hpp"
#include "scram/rules/NetworkTrafficRule.hpp"
#include "scram/rules/NetworkLatencyRule.hpp"
#include "scram/rules/VpnTunnelRule.hpp"
#include "scram/rules/DiskStorageRule.hpp"
#include "scram/rules/ThreadSchedulingRule.hpp"
#include "scram/rules/HandleObjectRule.hpp"
#include "scram/rules/DisplayConfigRule.hpp"
#include "scram/rules/FrameTimeRule.hpp"
#include "scram/rules/ProcessTriageRule.hpp"
#include "scram/rules/OsKernelRule.hpp"
#include "scram/rules/SecurityIntegrityRule.hpp"
#include "scram/rules/PowerBatteryRule.hpp"
#include "scram/rules/ThermalCoolingRule.hpp"
#include "scram/rules/HardwareSensorsRule.hpp"
#include "scram/rules/FilesystemDataRule.hpp"
#include "scram/rules/RegistryConfigRule.hpp"
#include "scram/rules/AudioMultimediaRule.hpp"
#include "scram/rules/ReliabilityRecoveryRule.hpp"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <string>

using namespace monix;

MonixApp::MonixApp() : paths_(ResolveAppPaths()) {
  QueryPerformanceFrequency(&qpcFrequency_);
  state_.session.id = GenerateSessionId();
  WriteDefaultConfigIfMissing();
  LoadConfig(false);
  LoadRuntimeAssets();

  std::error_code ec;
  std::filesystem::create_directories(paths_.exportsDir, ec);
  // LOG is session-only. Historical log files are intentionally not loaded.
  auth_.Init(paths_.configFile);
  kernel_.Initialize(&auth_);

  scramEngine_.AddRule(std::make_unique<monix::CpuPressureRule>());
  scramEngine_.AddRule(std::make_unique<monix::RamExhaustionRule>());
  scramEngine_.AddRule(std::make_unique<monix::ThermalDriftRule>());
  scramEngine_.AddRule(std::make_unique<monix::GpuUtilizationRule>());
  scramEngine_.AddRule(std::make_unique<monix::GpuVramRule>());
  scramEngine_.AddRule(std::make_unique<monix::GpuDriverRule>());
  scramEngine_.AddRule(std::make_unique<monix::GpuThermalPowerFanRule>());
  scramEngine_.AddRule(std::make_unique<monix::TdrStabilityRule>());
  scramEngine_.AddRule(std::make_unique<monix::CpuIdentityRule>());
  scramEngine_.AddRule(std::make_unique<monix::MemorySubsystemRule>());
  scramEngine_.AddRule(std::make_unique<monix::NetworkTopologyRule>());
  scramEngine_.AddRule(std::make_unique<monix::NetworkTrafficRule>());
  scramEngine_.AddRule(std::make_unique<monix::NetworkLatencyRule>());
  scramEngine_.AddRule(std::make_unique<monix::VpnTunnelRule>());
  scramEngine_.AddRule(std::make_unique<monix::DiskStorageRule>());
  scramEngine_.AddRule(std::make_unique<monix::ThreadSchedulingRule>());
  scramEngine_.AddRule(std::make_unique<monix::HandleObjectRule>());
  scramEngine_.AddRule(std::make_unique<monix::DisplayConfigRule>());
  scramEngine_.AddRule(std::make_unique<monix::FrameTimeRule>());
  scramEngine_.AddRule(std::make_unique<monix::ProcessTriageRule>());
  scramEngine_.AddRule(std::make_unique<monix::OsKernelRule>());
  scramEngine_.AddRule(std::make_unique<monix::SecurityIntegrityRule>());
  scramEngine_.AddRule(std::make_unique<monix::PowerBatteryRule>());
  scramEngine_.AddRule(std::make_unique<monix::ThermalCoolingRule>());
  scramEngine_.AddRule(std::make_unique<monix::HardwareSensorsRule>());
  scramEngine_.AddRule(std::make_unique<monix::FilesystemDataRule>());
  scramEngine_.AddRule(std::make_unique<monix::RegistryConfigRule>());
  scramEngine_.AddRule(std::make_unique<monix::AudioMultimediaRule>());
  scramEngine_.AddRule(std::make_unique<monix::ReliabilityRecoveryRule>());

  monix::LogManagerConfig logConfig;
  logConfig.minLevel = config_.logLevel;
  logConfig.deduplicate = false; // Preserve each actual event as its own record.
  logConfig.logMilliseconds = config_.logMilliseconds;
  logConfig.bufferSize = 0; // No artificial record-count cap during the session.
  logConfig.historyCapacity = config_.historyCapacity;
  logConfig.sessionId = state_.session.id;
  logConfig.userId = config_.userId;
  logManager_ = std::make_unique<monix::LogManager>(logConfig);

  monix::NotificationQueueConfig nqConfig;
  nqConfig.enabled = config_.notificationsEnabled;
  nqConfig.durationMs = config_.notificationDurationMs;
  nqConfig.maxStack = config_.notificationMaxStack;
  notifQueue_ = std::make_unique<monix::NotificationQueue>(nqConfig);

  soundPlayer_ = std::make_unique<monix::SoundPlayer>(
      paths_.soundDir, config_.soundEnabled, state_.loggedIn);

  logManager_->SetOnNotification([this](const LogEntry& entry) {
    notifQueue_->Queue(entry);
  });
  logManager_->SetOnSound([this]() {
    soundPlayer_->PlayLogSound();
  });

  if (paths_.shaderScanOmitted > 0) {
    PushLog(
      L"CONFIG",
      L"WARNING",
      L"Shader scan skipped " + std::to_wstring(paths_.shaderScanOmitted) + L" inaccessible entries",
      ColorRole::Warning,
      L"config",
      L"runtime",
      L"shader_scan=partial"
    );
  }

  eventBus_.SubscribeAll([this](const monix::SystemEvent& e) {
    if (e.type == L"ScramFindingEmitted" || e.type == L"SnapshotCollected") {
      return;
    }
    ColorRole color = ColorRole::Success;
    EventType eventType = EventType::StateChange;
    const wchar_t* logSeverity = L"INFO";
    switch (e.severity) {
      case EventSeverity::Critical:
        color = ColorRole::Fatal;
        logSeverity = L"CRITICAL";
        eventType = EventType::Error;
        break;
      case EventSeverity::High:
        color = ColorRole::Error;
        logSeverity = L"ERROR";
        eventType = EventType::Error;
        break;
      case EventSeverity::Medium:
        color = ColorRole::Warning;
        logSeverity = L"WARNING";
        eventType = EventType::Warning;
        break;
      case EventSeverity::Low:
        color = ColorRole::Kernel;
        logSeverity = L"NOTICE";
        break;
      case EventSeverity::Info:
        color = ColorRole::Success;
        logSeverity = L"INFO";
        break;
    }
    std::wstring metadata = L"event=" + e.type;
    if (!e.correlationId.empty()) {
      metadata = L"corr=" + e.correlationId + L" " + metadata;
    }
    if (!e.metadata.empty()) {
      metadata += L" " + e.metadata;
    }
    PushLog(EventCategoryName(e.category), logSeverity,
      e.description, color, e.subsystem.empty() ? L"core" : e.subsystem,
      L"monix", metadata, eventType);
  });
  notifQueue_->onAlertSound = [this](int level) {
    soundPlayer_->PlayAlertSound(level);
  };

  SeedReferenceState();

  {
    auto shadersDir = paths_.rootDir / "Shaders";
    if (std::filesystem::exists(shadersDir)) {
      shaderLibrary_ = std::make_unique<monix::renderer_vk::ShaderLibrary>(shadersDir);
      shaderLibrary_->scan();

      monix::renderer_vk::ShaderRuntimeConfig rtConfig;
      rtConfig.rootDirectory = paths_.rootDir;
      rtConfig.shaderCacheDirectory = paths_.rootDir / "cache" / "shaders";
      rtConfig.slangcPath = paths_.rootDir / "tools" / "slangc.exe";
      rtConfig.includeDirectories = { shadersDir };
      std::filesystem::create_directories(rtConfig.shaderCacheDirectory);

      shaderRuntime_ = std::make_unique<monix::renderer_vk::ShaderRuntime>(std::move(rtConfig));
      shaderRuntime_->initialize();

      shaderCompiler_ = std::make_unique<monix::renderer_vk::ShaderLibraryCompiler>(*shaderLibrary_, *shaderRuntime_);
      shaderBrowserPanel_ = std::make_unique<monix::renderer_vk::ShaderBrowserPanel>(*shaderLibrary_, *shaderCompiler_, *shaderRuntime_, state_.shaderUi.panel);
    }
  }
}

MonixApp::~MonixApp() {
  StopTelemetry();
  pipeline_.StopRelay();
  // LogManager owns the session buffer; it is discarded with this instance.

  if (gdiRenderer_) {
    gdiRenderer_->shutdown();
    gdiRenderer_.reset();
  }
  win98Assets_.Clear();
  ShutdownOpenGlBootstrap();
  if (win98Fonts_.msSansSerif) DeleteObject(win98Fonts_.msSansSerif);
  if (win98Fonts_.titleBar) DeleteObject(win98Fonts_.titleBar);
  if (win98Fonts_.menuFont) DeleteObject(win98Fonts_.menuFont);
  if (win98Fonts_.smallFont) DeleteObject(win98Fonts_.smallFont);
  if (win98Fonts_.logFont) DeleteObject(win98Fonts_.logFont);
  DestroyUiFonts();
  if (largeIcon_) {
    DestroyIcon(largeIcon_);
  }
  if (smallIcon_) {
    DestroyIcon(smallIcon_);
  }
  if (privateFontLoaded_) {
    if (!paths_.fontList.empty() && state_.currentFontIndex < static_cast<int>(paths_.fontList.size())) {
      const auto& font = paths_.fontList[state_.currentFontIndex];
      if (!font.filePath.empty()) {
        RemoveFontResourceExW(font.filePath.c_str(), FR_PRIVATE, nullptr);
      }
    } else if (std::filesystem::exists(paths_.fontFile)) {
      RemoveFontResourceExW(paths_.fontFile.c_str(), FR_PRIVATE, nullptr);
    }
  }
  if (headingPrivateFontLoaded_ && !headingFontFile_.empty()) {
    RemoveFontResourceExW(headingFontFile_.c_str(), FR_PRIVATE, nullptr);
  }
}

void MonixApp::WriteDefaultConfigIfMissing() const {
  monix::WriteDefaultConfigIfMissing(paths_.configFile);
}

void MonixApp::LoadConfig(bool logEvent) {
  std::vector<std::string> rejectedKeys;
  {
    std::unique_lock<std::shared_mutex> lock(configMutex_);
    config_ = monix::LoadConfigFromFile(paths_.configFile, &rejectedKeys);
    monix::SetAccentColorPreset(config_.accentColorPreset);
  }

  // Apply settings that have live runtime setters. LoadConfig() also runs during
  // construction, so each subsystem is updated only after it exists.
  Config runtimeConfig;
  {
    std::shared_lock<std::shared_mutex> lock(configMutex_);
    runtimeConfig = config_;
  }
  bool loggedIn = false;
  {
    std::lock_guard<std::recursive_mutex> lock(stateMutex_);
    loggedIn = state_.loggedIn;
  }

  if (logManager_) {
    logManager_->SetMinLevel(runtimeConfig.logLevel);
    logManager_->SetDeduplicate(false); // Keep each received event independently inspectable.
    logManager_->SetLogMilliseconds(runtimeConfig.logMilliseconds);
  }
  if (notifQueue_) {
    notifQueue_->Reconfigure(monix::NotificationQueueConfig{
      runtimeConfig.notificationsEnabled,
      static_cast<int>(runtimeConfig.notificationDurationMs),
      runtimeConfig.notificationMaxStack
    });
  }
  if (soundPlayer_) {
    soundPlayer_->SetEnabled(runtimeConfig.soundEnabled);
    soundPlayer_->SetLoggedIn(loggedIn);
  }
  if (hwnd_) {
    SetFrameTimer();
  }

  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  state_.intro.active = false;

  TrimHistoryBuffers(runtimeConfig.historyCapacity);
  if (!runtimeConfig.notificationsEnabled || runtimeConfig.notificationMaxStack <= 0) {
    state_.notifState.items.clear();
  } else if (static_cast<int>(state_.notifState.items.size()) > runtimeConfig.notificationMaxStack) {
    state_.notifState.items.resize(runtimeConfig.notificationMaxStack);
  }

  if (!rejectedKeys.empty() && logManager_) {
    std::wstring joined;
    for (size_t i = 0; i < rejectedKeys.size(); ++i) {
      if (i > 0) joined += L", ";
      joined += Utf8ToWide(rejectedKeys[i]);
    }
    PushLog(
      L"CONFIG",
      L"WARNING",
      L"Rejected config keys: " + joined,
      ColorRole::Warning,
      L"config",
      L"runtime",
      L"rejected=" + std::to_wstring(rejectedKeys.size())
    );
  }

  if (logEvent) {
    PushLog(
      L"CONFIG",
      L"INFO",
      L"Live parameters reloaded. Delay=" + std::to_wstring(runtimeConfig.telemetryIntervalMs) +
        L"ms, font scale=" + FormatDecimal(runtimeConfig.fontScale) +
        L", log lines=" + std::to_wstring(runtimeConfig.logVisibleLines) +
        L", view=" + LogViewModeText(runtimeConfig.logViewMode),
      ColorRole::UserInput,
      L"config",
      L"runtime",
      L"reload=true"
    );
    SetToast(L"monix.ini reloaded");
  }
}

bool MonixApp::SaveConfig() const {
  // Persist a coherent snapshot; config_ can be reloaded or changed by UI actions.
  const Config configSnapshot = GetConfig();
  return monix::SaveConfigToFile(paths_.configFile, configSnapshot);
}

void MonixApp::TrimHistoryBuffers(int historyCapacity) {
  const auto trim = [historyCapacity](std::vector<double>& values) {
    if (historyCapacity > 0 && static_cast<int>(values.size()) > historyCapacity) {
      values.erase(values.begin(), values.begin() + (values.size() - historyCapacity));
    }
  };

  trim(state_.history.cpu);
  trim(state_.history.ram);
  trim(state_.history.gpu);
  trim(state_.history.netUpload);
  trim(state_.history.net);
  trim(state_.history.latency);
  trim(state_.logState.warnHistory);
  trim(state_.logState.errHistory);
  trim(state_.logState.critHistory);
  trim(state_.logState.kernelHistory);
  trim(state_.logState.netHistory);
}

int MonixApp::Run(HINSTANCE instance, int showCommand) {
  AddVectoredExceptionHandler(0, CrashVehHandler);
  monix::InstallTerminateHandler();
  instance_ = instance;
  appStartTickMs_ = GetTickCount64();
  if (!CreateMainWindow(instance, showCommand)) {
    return 1;
  }

  {
    std::lock_guard<std::recursive_mutex> lock(stateMutex_);
    if (openGl_.available) {
      PushLog(L"OPENGL", L"INFO", L"Window context ready: " + openGl_.version + L" on " + openGl_.renderer + L".", ColorRole::UserInput, L"opengl", L"bootstrap", L"ready=true");
      PushLog(L"OPENGL", L"INFO", openGl_.status, ColorRole::Primary, L"opengl", L"postprocess", L"ready=true");
    } else {
      PushLog(L"OPENGL", L"WARNING", L"Window OpenGL context is not available yet. Falling back to raw GDI.", ColorRole::Warning, L"opengl", L"bootstrap", L"ready=false");
    }
  }

  {
    bool relayEnabled = false;
    {
      std::shared_lock<std::shared_mutex> lock(configMutex_);
      relayEnabled = config_.relayEnabled;
    }
    if (relayEnabled) {
      pipeline_.InitializeRelay(monix::WsConfig{8421});
      const bool relayOk = pipeline_.StartRelay();
      PushLog(L"RELAY", relayOk ? L"SUCCESS" : L"ERROR",
        relayOk
          ? L"Telemetry relay online: ws://127.0.0.1:8421 http://127.0.0.1:8422"
          : L"Telemetry relay failed to bind port 8421.",
        relayOk ? ColorRole::Success : ColorRole::Error,
        L"relay", L"startup", L"event=relay_start");
    }
  }

  StartTelemetry();
  SetFrameTimer();

  MSG message {};
  while (GetMessageW(&message, nullptr, 0, 0) > 0) {
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }

  return static_cast<int>(message.wParam);
}

void MonixApp::SetFrameTimer() {
  if (!hwnd_) {
    return;
  }
  int intervalMs = 33;
  {
    std::shared_lock<std::shared_mutex> lock(configMutex_);
    intervalMs = config_.frameIntervalMs;
  }
  KillTimer(hwnd_, kFrameTimerId);
  SetTimer(hwnd_, kFrameTimerId, intervalMs, nullptr);
}

void MonixApp::TransitionToLoggedIn() {
  state_.loggedIn = true;
  state_.intro.active = config_.introEnabled;
  PushLog(L"SYSTEM", L"SUCCESS", L"Kernel initialized — terminal unlocked", ColorRole::Success);
}
