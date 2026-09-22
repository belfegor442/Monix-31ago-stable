#include "MonixApp_full.hpp"
#include "MonixAppHelpers_full.hpp"
#include "monixapp_globals.hpp"

MonixApp::MonixApp() : paths_(ResolveAppPaths()), core_(monix::CoreConfig{}) {
  QueryPerformanceFrequency(&qpcFrequency_);
  state_.sessionId = GenerateSessionId();
  WriteDefaultConfigIfMissing();
  LoadConfig(false);
  LoadRuntimeAssets();
  std::filesystem::create_directories(paths_.logsDir);
  std::filesystem::create_directories(paths_.exportsDir);
  LoadRecentLogHistory();
  auth_.Init(paths_.configFile);
  kernel_.Initialize(&auth_);
  core_.Initialize();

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
      shaderBrowserPanel_ = std::make_unique<monix::renderer_vk::ShaderBrowserPanel>(*shaderLibrary_, *shaderCompiler_, *shaderRuntime_, state_.shaderBrowser);
    }
  }
}

MonixApp::~MonixApp() {
  StopTelemetry();
  FlushLogQueues(true);
  ShutdownOpenGlBootstrap();
  DestroyUiFonts();
  win98Fonts_.Destroy();
  win98Assets_.Clear();
  largeIcon_.reset();
  smallIcon_.reset();
  if (privateFontLoaded_) {
    if (!paths_.fontList.empty() && state_.currentFontIndex >= 0 && state_.currentFontIndex < static_cast<int>(paths_.fontList.size())) {
      const auto& font = paths_.fontList[state_.currentFontIndex];
      if (!font.filePath.empty()) {
        RemoveFontResourceExW(font.filePath.c_str(), FR_PRIVATE, nullptr);
      }
    } else if (std::filesystem::exists(paths_.fontFile)) {
      RemoveFontResourceExW(paths_.fontFile.c_str(), FR_PRIVATE, nullptr);
    }
    privateFontLoaded_ = false;
  }
}

void MonixApp::WriteDefaultConfigIfMissing() const {
  if (std::filesystem::exists(paths_.configFile)) {
    return;
  }

  std::ofstream output(paths_.configFile);
  output << "; Monix runtime configuration\n";
  output << "; Settings can be edited live from the Settings tab or reloaded with F5.\n";
  output << "delay_ms=75\n";
  output << "frame_interval_ms=33\n";
  output << "font_scale=1.12\n";
  output << "log_buffer_size=480\n";
  output << "log_visible_lines=26\n";
  output << "log_level=debug\n";
  output << "log_view=structured\n";
  output << "log_milliseconds=true\n";
  output << "log_json_enabled=true\n";
  output << "log_plain_enabled=true\n";
  output << "log_flush_interval_ms=1200\n";
  output << "log_max_file_bytes=1048576\n";
  output << "log_retention_days=7\n";
  output << "log_deduplicate=true\n";
  output << "pause_live_logs=false\n";
  output << "notifications_enabled=true\n";
  output << "sound_enabled=true\n";
  output << "notification_duration_ms=4200\n";
  output << "notification_max_stack=4\n";
  output << "analytics_history_enabled=true\n";
  output << "history_capacity=120\n";
  output << "user_id=local\n";
  output << "intro_enabled=true\n";
  output << "intro_step_px=18\n";
  output << "intro_hold_ms=1050\n";
  output << "intro_credit_delay_ms=260\n";
  output << "crt_enabled=false\n";
  output << "crt_scanline_spacing=3\n";
  output << "crt_ghost_offset=1\n";
  output << "crt_curvature_strength=0.0\n";
  output << "crt_scanline_intensity=0.0\n";
  output << "crt_chromatic_aberration=0.0\n";
  output << "crt_phosphor_glow=0.0\n";
  output << "crt_flicker_amount=0.0\n";
  output << "crt_noise_amount=0.0\n";
  output << "crt_vignette_strength=0.0\n";
  output << "crt_sharpness=0.0\n";
  output << "crt_rgb_shift=0.0\n";
  output << "crt_grain=0.0\n";
  output << "crt_jitter=0.0\n";
  output << "crt_subpixel_mode=0.0\n";
  output << "crt_bloom=0.0\n";
  output << "crt_burn_in_enabled=false\n";
  output << "crt_burn_in_intensity=0.0\n";
  output << "crt_burn_in_decay_rate=1.0\n";
}

void MonixApp::LoadRuntimeAssets() {
  if (IsCoreMonitorThemeActive() && !paths_.fontList.empty()) {
    for (size_t i = 0; i < paths_.fontList.size(); ++i) {
      const auto& candidate = paths_.fontList[i];
      const std::wstring marker = ToUpper(
        candidate.displayName + L" " + candidate.faceName + L" " + candidate.filePath
      );
      if (
        marker.find(L"OLDSCHOOL") != std::wstring::npos ||
        marker.find(L"VGA") != std::wstring::npos ||
        marker.find(L"437") != std::wstring::npos ||
        marker.find(L"DOS") != std::wstring::npos
      ) {
        state_.currentFontIndex = static_cast<int>(i);
        break;
      }
    }
  }

  if (privateFontLoaded_) {
    if (!paths_.fontList.empty() && state_.currentFontIndex >= 0 && state_.currentFontIndex < static_cast<int>(paths_.fontList.size())) {
      const auto& prev = paths_.fontList[state_.currentFontIndex];
      if (!prev.filePath.empty()) {
        RemoveFontResourceExW(prev.filePath.c_str(), FR_PRIVATE, nullptr);
      }
    } else {
      RemoveFontResourceExW(paths_.fontFile.c_str(), FR_PRIVATE, nullptr);
    }
    privateFontLoaded_ = false;
  }
  if (!paths_.fontList.empty() && state_.currentFontIndex >= 0 && state_.currentFontIndex < static_cast<int>(paths_.fontList.size())) {
    const auto& font = paths_.fontList[state_.currentFontIndex];
    if (!font.filePath.empty() && std::filesystem::exists(font.filePath)) {
      if (AddFontResourceExW(font.filePath.c_str(), FR_PRIVATE, nullptr) > 0) {
        privateFontLoaded_ = true;
        fontFace_ = font.faceName;
        return;
      }
    }
  }
  if (std::filesystem::exists(paths_.fontFile)) {
    if (AddFontResourceExW(paths_.fontFile.c_str(), FR_PRIVATE, nullptr) > 0) {
      privateFontLoaded_ = true;
      fontFace_ = L"VHS Gothic";
    }
  }
}

void MonixApp::SwitchFont(int direction) {
  if (paths_.fontList.size() <= 1) return;
  if (state_.currentFontIndex < 0 || state_.currentFontIndex >= static_cast<int>(paths_.fontList.size())) {
    state_.currentFontIndex = 0;
  }
  if (privateFontLoaded_) {
    const auto& old = paths_.fontList[state_.currentFontIndex];
    if (!old.filePath.empty()) {
      RemoveFontResourceExW(old.filePath.c_str(), FR_PRIVATE, nullptr);
    }
    privateFontLoaded_ = false;
  }
  state_.currentFontIndex = (state_.currentFontIndex + direction + static_cast<int>(paths_.fontList.size())) % static_cast<int>(paths_.fontList.size());
  LoadRuntimeAssets();
  CreateUiFonts();
}

void MonixApp::LoadRecentLogHistory() {
  if (!std::filesystem::exists(paths_.logsDir)) {
    return;
  }

  std::vector<std::filesystem::directory_entry> logFiles;
  for (const auto& entry : std::filesystem::directory_iterator(paths_.logsDir)) {
    if (entry.is_regular_file() && entry.path().extension() == L".log") {
      logFiles.push_back(entry);
    }
  }
  if (logFiles.empty()) {
    return;
  }

  std::sort(logFiles.begin(), logFiles.end(), [](const auto& left, const auto& right) {
    return left.last_write_time() > right.last_write_time();
  });

  const int limit = std::max(48, config_.logBufferSize - 24);
  std::ifstream input(logFiles.front().path(), std::ios::binary);
  if (!input) {
    return;
  }

  std::vector<std::string> lines;
  lines.reserve(limit);
  std::string line;
  while (std::getline(input, line)) {
    line = TrimAscii(line);
    if (line.empty()) {
      continue;
    }
    if (static_cast<int>(lines.size()) == limit) {
      lines.erase(lines.begin());
    }
    lines.push_back(line);
  }

  const auto resolveColor = [](const std::wstring& domain, LogLevel level) {
    switch (level) {
      case LogLevel::Critical: return ColorRole::Fatal;
      case LogLevel::Error: return ColorRole::Error;
      case LogLevel::Warn: return ColorRole::Warning;
      default: break;
    }

    const std::wstring upper = ToUpper(domain);
    if (upper == L"NETWORK") return ColorRole::Network;
    if (upper == L"SCRAM") return ColorRole::Scram;
    if (upper == L"KERNEL") return ColorRole::Kernel;
    if (upper == L"CPU" || upper == L"GPU" || upper == L"RAM" || upper == L"DISK") return ColorRole::Warning;
    if (upper == L"SYSTEM" || upper == L"CONFIG") return ColorRole::Success;
    if (upper == L"OPENGL" || upper == L"LOG") return ColorRole::UserInput;
    return ColorRole::Primary;
  };

  auto extractBracketValue = [](const std::wstring& source, std::size_t& cursor) {
    while (cursor < source.size() && source[cursor] == L' ') {
      ++cursor;
    }
    if (cursor >= source.size() || source[cursor] != L'[') {
      return std::wstring();
    }
    const std::size_t end = source.find(L']', cursor);
    if (end == std::wstring::npos) {
      return std::wstring();
    }
    const std::wstring value = source.substr(cursor + 1, end - cursor - 1);
    cursor = end + 1;
    return value;
  };

  std::uint64_t highestEventId = 0;
  for (auto it = lines.rbegin(); it != lines.rend(); ++it) {
    const std::wstring raw = Utf8ToWide(*it);
    const std::size_t firstSpace = raw.find(L' ');
    if (firstSpace == std::wstring::npos) {
      continue;
    }

    LogEntry entry;
    entry.fullTimestamp = raw.substr(0, firstSpace);
    if (entry.fullTimestamp.size() >= 23) {
      entry.time = entry.fullTimestamp.substr(11, 12);
    } else if (entry.fullTimestamp.size() >= 19) {
      entry.time = entry.fullTimestamp.substr(11);
    } else {
      entry.time = entry.fullTimestamp;
    }

    std::size_t cursor = firstSpace + 1;
    entry.severity = extractBracketValue(raw, cursor);
    entry.domain = extractBracketValue(raw, cursor);
    const std::wstring modulePart = extractBracketValue(raw, cursor);
    const std::wstring servicePart = extractBracketValue(raw, cursor);
    const std::wstring sessionPart = extractBracketValue(raw, cursor);
    const std::wstring eventPart = extractBracketValue(raw, cursor);
    const std::wstring pidPart = extractBracketValue(raw, cursor);
    const std::wstring tidPart = extractBracketValue(raw, cursor);
    entry.module = modulePart.rfind(L"module=", 0) == 0 ? modulePart.substr(7) : L"history";
    entry.service = servicePart.rfind(L"service=", 0) == 0 ? servicePart.substr(8) : L"history";
    entry.sessionId = sessionPart.rfind(L"session=", 0) == 0 ? sessionPart.substr(8) : L"history";

    if (eventPart.rfind(L"event=", 0) == 0) {
      entry.eventId = static_cast<std::uint64_t>(_wtoi64(eventPart.substr(6).c_str()));
    }
    if (pidPart.rfind(L"pid=", 0) == 0) {
      entry.processId = static_cast<DWORD>(_wtoi(pidPart.substr(4).c_str()));
    }
    if (tidPart.rfind(L"tid=", 0) == 0) {
      entry.threadId = static_cast<DWORD>(_wtoi(tidPart.substr(4).c_str()));
    }

    while (cursor < raw.size() && raw[cursor] == L' ') {
      ++cursor;
    }
    std::wstring payload = cursor < raw.size() ? raw.substr(cursor) : L"";
    const std::size_t metadataStart = payload.rfind(L" { ");
    if (metadataStart != std::wstring::npos && !payload.empty() && payload.back() == L'}') {
      entry.message = payload.substr(0, metadataStart);
      entry.metadata = payload.substr(metadataStart + 3, payload.size() - metadataStart - 4);
    } else {
      entry.message = payload;
    }

    entry.level = ParseLogLevel(entry.severity);
    entry.severity = LogLevelText(entry.level);
    entry.color = resolveColor(entry.domain, entry.level);
    highestEventId = std::max(highestEventId, entry.eventId);
    state_.logs.push_back(std::move(entry));
  }

  state_.nextEventId = std::max(state_.nextEventId, highestEventId + 1);
}

void MonixApp::LoadConfig(bool logEvent) {
  Config next = config_;
  std::ifstream input(paths_.configFile);

  if (input) {
    std::string line;
    while (std::getline(input, line)) {
      line = TrimAscii(line);
      if (line.empty() || line[0] == ';' || line[0] == '#') {
        continue;
      }
      const auto separator = line.find('=');
      if (separator == std::string::npos) {
        continue;
      }

      const std::string key = ToLowerAscii(TrimAscii(line.substr(0, separator)));
      const std::string value = TrimAscii(line.substr(separator + 1));

      if (key == "border_image") {
        next.borderImage = Utf8ToWide(value);
      } else if (key == "log_buffer_size") {
        int parsed = 0;
        if (TryParseInt(value, parsed)) {
          next.logBufferSize = std::clamp(parsed, 64, 800);
        }
      } else if (key == "log_max_file_bytes") {
        UINT parsed = 0;
        if (TryParseUInt(value, parsed)) {
          next.logMaxFileBytes = std::clamp<std::uint64_t>(parsed, 65536ull, 32ull * 1024ull * 1024ull);
        }
      } else if (key == "user_id") {
        next.userId = Utf8ToWide(value);
      } else {
        monix::RegistryLoadSetting(key, value, next);
      }
    }
  }

  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  config_ = next;
  state_.intro.active = false;

  TrimHistoryBuffers();
  if (!config_.notificationsEnabled) {
    state_.notifications.clear();
  } else if (static_cast<int>(state_.notifications.size()) > config_.notificationMaxStack) {
    state_.notifications.resize(config_.notificationMaxStack);
  }

  if (logEvent) {
    PushLog(
      L"CONFIG",
      L"INFO",
      L"Live parameters reloaded. Delay=" + std::to_wstring(config_.telemetryIntervalMs) +
        L"ms, font scale=" + FormatDecimal(config_.fontScale) +
        L", log lines=" + std::to_wstring(config_.logVisibleLines) +
        L", view=" + LogViewModeText(config_.logViewMode),
      ColorRole::UserInput,
      L"config",
      L"runtime",
      L"reload=true"
    );
    SetToast(L"monix.ini reloaded");
  }
}

void MonixApp::SaveConfig() const {
  std::ofstream output(paths_.configFile, std::ios::trunc);
  if (!output) {
    return;
  }

  output << "; Monix runtime configuration\n";
  output << "; Settings can be edited live from the Settings tab or reloaded with F5.\n\n";

  const auto& registry = monix::GetSettingsRegistry();
  for (const auto& def : registry) {
    monix::RegistrySaveSetting(def.id, config_, output);
  }

  output << "\nborder_image=" << WideToUtf8(config_.borderImage) << "\n";
  output << "log_buffer_size=" << config_.logBufferSize << "\n";
  output << "log_max_file_bytes=" << config_.logMaxFileBytes << "\n";
  output << "user_id=" << WideToUtf8(config_.userId) << "\n";
}

void MonixApp::TrimHistoryBuffers() {
  const auto trim = [this](std::vector<double>& values) {
    if (config_.historyCapacity > 0 && static_cast<int>(values.size()) > config_.historyCapacity) {
      values.erase(values.begin(), values.begin() + (values.size() - config_.historyCapacity));
    }
  };

  trim(state_.cpuHistory);
  trim(state_.ramHistory);
  trim(state_.gpuHistory);
  trim(state_.netUploadHistory);
  trim(state_.netHistory);
  trim(state_.latencyHistory);
  trim(state_.logWarnHistory);
  trim(state_.logErrHistory);
  trim(state_.logCritHistory);
  trim(state_.logKernelHistory);
  trim(state_.logNetHistory);
}

std::wstring MonixApp::SettingLabel(SettingId id) const {
  return monix::RegistrySettingLabel(id);
}

std::wstring MonixApp::SettingValueText(SettingId id) const {
  std::wstring registryText = monix::RegistrySettingValueText(id, config_);
  if (!registryText.empty()) return registryText;

  const auto yesNo = [](bool value) {
    return std::wstring(value ? L"YES" : L"NO");
  };

  switch (id) {
    case SettingId::LogLevel: return LogLevelText(config_.logLevel);
    case SettingId::LogViewMode: return LogViewModeText(config_.logViewMode);
    case SettingId::FontFaceIndex: {
      if (!paths_.fontList.empty()) {
        const auto& font = paths_.fontList[state_.currentFontIndex % paths_.fontList.size()];
        return font.displayName;
      }
      return L"DEFAULT";
    }
    case SettingId::FrameTargetFps: {
      if (config_.frameTargetFps == 0) return L"UNLIMITED";
      return std::to_wstring(config_.frameTargetFps) + L" FPS";
    }
    case SettingId::WindowOpacity: {
      wchar_t buf[16]; swprintf(buf, 16, L"%d%%", static_cast<int>(config_.windowOpacity * 100));
      return buf;
    }
    default: return L"-";
  }
}

SettingMutation MonixApp::AdjustSetting(SettingId id, int direction) {
  SettingMutation mutation;
  mutation.id = id;
  mutation.label = SettingLabel(id);
  const int step = direction < 0 ? -1 : 1;

  const auto changeBool = [&](bool& value) {
    value = !value;
    mutation.changed = true;
  };
  const auto changeUInt = [&](UINT& value, UINT delta, UINT minimum, UINT maximum) {
    const UINT candidate = step < 0 ?
      (value > minimum ? value - std::min(delta, value - minimum) : value) :
      (value < maximum ? std::min(maximum, value + delta) : value);
    if (candidate != value) {
      value = candidate;
      mutation.changed = true;
    }
  };
  const auto changeInt = [&](int& value, int delta, int minimum, int maximum) {
    const int candidate = std::clamp(value + (step * delta), minimum, maximum);
    if (candidate != value) {
      value = candidate;
      mutation.changed = true;
    }
  };
  const auto changeDouble = [&](double& value, double delta, double minimum, double maximum) {
    const double candidate = std::clamp(value + (step * delta), minimum, maximum);
    if (std::fabs(candidate - value) > 0.0005) {
      value = candidate;
      mutation.changed = true;
    }
  };

  switch (id) {
    case SettingId::TelemetryIntervalMs:
      changeUInt(config_.telemetryIntervalMs, 25u, 50u, 5000u);
      mutation.requestRefresh = mutation.changed;
      break;
    case SettingId::FrameIntervalMs:
      changeUInt(config_.frameIntervalMs, 1u, 16u, 100u);
      mutation.resetFrameTimer = mutation.changed;
      break;
    case SettingId::FontScale:
      changeDouble(config_.fontScale, 0.05, 0.85, 1.8);
      mutation.recreateFonts = mutation.changed;
      break;
    case SettingId::IntroEnabled:
      changeBool(config_.introEnabled);
      break;
    case SettingId::NotificationsEnabled:
      changeBool(config_.notificationsEnabled);
      mutation.clearNotifications = mutation.changed && !config_.notificationsEnabled;
      break;
    case SettingId::SoundEnabled:
      changeBool(config_.soundEnabled);
      break;
    case SettingId::NotificationDurationMs:
      changeUInt(config_.notificationDurationMs, 200u, 1000u, 12000u);
      break;
    case SettingId::NotificationMaxStack:
      changeInt(config_.notificationMaxStack, 1, 1, 8);
      break;
    case SettingId::AnalyticsHistoryEnabled:
      changeBool(config_.analyticsHistoryEnabled);
      break;
    case SettingId::HistoryCapacity:
      changeInt(config_.historyCapacity, 12, 24, 720);
      mutation.trimHistory = mutation.changed;
      break;
    case SettingId::LogVisibleLines:
      changeInt(config_.logVisibleLines, 1, 8, 48);
      break;
    case SettingId::LogLevel: {
      int index = LogLevelRank(config_.logLevel);
      index = std::clamp(index + step, 0, 4);
      const LogLevel next = static_cast<LogLevel>(index);
      if (next != config_.logLevel) {
        config_.logLevel = next;
        mutation.changed = true;
      }
      break;
    }
    case SettingId::LogViewMode: {
      int index = static_cast<int>(config_.logViewMode);
      index += step;
      if (index < 0) index = 2;
      if (index > 2) index = 0;
      const LogViewMode next = static_cast<LogViewMode>(index);
      if (next != config_.logViewMode) {
        config_.logViewMode = next;
        mutation.changed = true;
      }
      break;
    }
    case SettingId::LogMilliseconds:
      changeBool(config_.logMilliseconds);
      break;
    case SettingId::LogJsonEnabled:
      changeBool(config_.logJsonEnabled);
      break;
    case SettingId::LogPlainEnabled:
      changeBool(config_.logPlainEnabled);
      break;
    case SettingId::LogFlushIntervalMs:
      changeUInt(config_.logFlushIntervalMs, 100u, 250u, 10000u);
      break;
    case SettingId::LogRetentionDays:
      changeUInt(config_.logRetentionDays, 1u, 1u, 90u);
      break;
    case SettingId::LogDeduplicate:
      changeBool(config_.logDeduplicate);
      break;
    case SettingId::PauseLiveLogs:
      changeBool(config_.pauseLiveLogs);
      break;
    case SettingId::CrtEnabled:
      changeBool(config_.crtEnabled);
      break;
    case SettingId::CrtCurvatureStrength:
      changeDouble(config_.crtCurvatureStrength, 0.02, 0.0, 0.6);
      break;
    case SettingId::CrtScanlineIntensity:
      changeDouble(config_.crtScanlineIntensity, 0.02, 0.0, 0.6);
      break;
    case SettingId::CrtScanlineSpacing:
      changeInt(config_.crtScanlineSpacing, 1, 2, 8);
      break;
    case SettingId::CrtChromaticAberration:
      changeDouble(config_.crtChromaticAberration, 0.005, 0.0, 0.16);
      break;
    case SettingId::CrtPhosphorGlow:
      changeDouble(config_.crtPhosphorGlow, 0.01, 0.0, 0.5);
      break;
    case SettingId::CrtFlickerAmount:
      changeDouble(config_.crtFlickerAmount, 0.002, 0.0, 0.08);
      break;
    case SettingId::CrtNoiseAmount:
      changeDouble(config_.crtNoiseAmount, 0.002, 0.0, 0.08);
      break;
    case SettingId::CrtVignetteStrength:
      changeDouble(config_.crtVignetteStrength, 0.02, 0.0, 0.6);
      break;
    case SettingId::CrtSharpness:
      changeDouble(config_.crtSharpness, 0.02, 0.0, 1.0);
      break;
    case SettingId::CrtGhostOffset:
      changeInt(config_.crtGhostOffset, 1, 0, 2);
      break;
    case SettingId::IntroStepPx:
      changeInt(config_.introStepPx, 2, 4, 64);
      break;
    case SettingId::IntroHoldMs:
      changeUInt(config_.introHoldMs, 100u, 200u, 5000u);
      break;
    case SettingId::IntroCreditDelayMs:
      changeUInt(config_.introCreditDelayMs, 50u, 0u, 2000u);
      break;
    case SettingId::BorderEnabled:
      changeBool(config_.borderEnabled);
      break;
    case SettingId::BorderChromaKeyR:
      changeDouble(config_.borderChromaKeyR, 0.05, 0.0, 1.0);
      break;
    case SettingId::BorderChromaKeyG:
      changeDouble(config_.borderChromaKeyG, 0.05, 0.0, 1.0);
      break;
    case SettingId::BorderChromaKeyB:
      changeDouble(config_.borderChromaKeyB, 0.05, 0.0, 1.0);
      break;
    case SettingId::BorderChromaKeyTolerance:
      changeDouble(config_.borderChromaKeyTolerance, 0.05, 0.0, 1.0);
      break;
    case SettingId::CrtRgbShift:
      changeDouble(config_.crtRgbShift, 0.005, 0.0, 0.1);
      break;
    case SettingId::CrtGrain:
      changeDouble(config_.crtGrain, 0.005, 0.0, 0.1);
      break;
    case SettingId::CrtJitter:
      changeDouble(config_.crtJitter, 0.01, 0.0, 1.0);
      break;
    case SettingId::CrtSubpixelMode:
      changeDouble(config_.crtSubpixelMode, 0.1, 0.0, 1.0);
      break;
    case SettingId::CrtBloom:
      changeDouble(config_.crtBloom, 0.02, 0.0, 0.5);
      break;
    case SettingId::CrtBurnInEnabled:
      changeBool(config_.crtBurnInEnabled);
      break;
    case SettingId::CrtBurnInIntensity:
      changeDouble(config_.crtBurnInIntensity, 0.02, 0.0, 1.0);
      break;
    case SettingId::CrtBurnInDecayRate:
      changeDouble(config_.crtBurnInDecayRate, 0.1, 0.01, 10.0);
      break;
    case SettingId::AccentColorPreset: {
      int index = std::clamp(config_.accentColorPreset, 0, 5);
      index += step;
      if (index < 0) index = 5;
      if (index > 5) index = 0;
      if (index != config_.accentColorPreset) {
        config_.accentColorPreset = index;
        mutation.changed = true;
      }
      break;
    }
    case SettingId::FontFaceIndex: {
      SwitchFont(step);
      if (paths_.fontList.empty()) {
        mutation.changed = false;
        break;
      }
      const auto idx = state_.currentFontIndex % static_cast<int>(paths_.fontList.size());
      const auto& font = paths_.fontList[idx];
      PushLog(L"ENGINE", L"INFO", L"Font switched to " + font.displayName + L" (" + font.faceName + L").", ColorRole::UserInput, L"engine", L"font", L"name=" + font.displayName);
      mutation.changed = true;
      mutation.recreateFonts = true;
      break;
    }
    case SettingId::DefaultTab: {
      int index = std::clamp(config_.defaultTab, 0, 5);
      index += step;
      if (index < 0) index = 5;
      if (index > 5) index = 0;
      if (index != config_.defaultTab) {
        config_.defaultTab = index;
        mutation.changed = true;
      }
      break;
    }
    case SettingId::MinimizeToTray:
      changeBool(config_.minimizeToTray);
      break;
    case SettingId::StartMaximized:
      changeBool(config_.startMaximized);
      break;
    case SettingId::SaveWindowPosition:
      changeBool(config_.saveWindowPosition);
      break;
    case SettingId::HotkeyToggleCrt: {
      int vk = config_.hotkeyToggleCrt;
      vk += (step > 0) ? 1 : -1;
      if (vk < 0) vk = 0;
      if (vk > 0xFF) vk = 0;
      if (vk != config_.hotkeyToggleCrt) {
        config_.hotkeyToggleCrt = vk;
        mutation.changed = true;
      }
      break;
    }
    case SettingId::HotkeyReloadConfig: {
      int vk = config_.hotkeyReloadConfig;
      vk += (step > 0) ? 1 : -1;
      if (vk < 0) vk = 0;
      if (vk > 0xFF) vk = 0;
      if (vk != config_.hotkeyReloadConfig) {
        config_.hotkeyReloadConfig = vk;
        mutation.changed = true;
      }
      break;
    }
    case SettingId::CrtBrightness:
      changeDouble(config_.crtBrightness, 0.05, 0.1, 2.0);
      break;
    case SettingId::CrtContrast:
      changeDouble(config_.crtContrast, 0.05, 0.1, 2.0);
      break;
    case SettingId::CrtSaturation:
      changeDouble(config_.crtSaturation, 0.05, 0.0, 3.0);
      break;
    case SettingId::CrtGamma:
      changeDouble(config_.crtGamma, 0.05, 0.1, 3.0);
      break;
    case SettingId::CrtScanlineMode: {
      int index = std::clamp(config_.crtScanlineMode, 0, 2);
      index += step;
      if (index < 0) index = 2;
      if (index > 2) index = 0;
      if (index != config_.crtScanlineMode) {
        config_.crtScanlineMode = index;
        mutation.changed = true;
      }
      break;
    }
    case SettingId::CrtInterlace:
      config_.crtInterlace = (config_.crtInterlace != 0) ? 0 : 1;
      mutation.changed = true;
      break;
    case SettingId::BorderImagePreset: {
      int index = std::clamp(config_.borderImagePreset, 0, 4);
      index += step;
      if (index < 0) index = 4;
      if (index > 4) index = 0;
      if (index != config_.borderImagePreset) {
        config_.borderImagePreset = index;
        mutation.changed = true;
      }
      break;
    }
    case SettingId::Language: {
      int index = std::clamp(config_.language, 0, 2);
      index += step;
      if (index < 0) index = 2;
      if (index > 2) index = 0;
      if (index != config_.language) {
        config_.language = index;
        mutation.changed = true;
        mutation.recreateFonts = true;
      }
      break;
    }
    case SettingId::ShowFps:
      config_.showFps = !config_.showFps;
      mutation.changed = true;
      break;
    case SettingId::WindowOpacity:
      changeDouble(config_.windowOpacity, 0.05, 0.3, 1.0);
      break;
    case SettingId::AlwaysOnTop:
      config_.alwaysOnTop = !config_.alwaysOnTop;
      mutation.changed = true;
      break;
    case SettingId::StartWithWindows:
      config_.startWithWindows = !config_.startWithWindows;
      mutation.changed = true;
      break;
    case SettingId::ThemeMode: {
      int index = std::clamp(config_.themeMode, 0, monix::ui::kWin98ThemeMode);
      index += step;
      if (index < 0) index = monix::ui::kWin98ThemeMode;
      if (index > monix::ui::kWin98ThemeMode) index = 0;
      if (index != config_.themeMode) {
        config_.themeMode = index;
        mutation.changed = true;
        mutation.recreateFonts = true;
      }
      break;
    }
    case SettingId::FrameTargetFps: {
      int index = std::clamp(config_.frameTargetFps, 0, 120);
      if (index == 0) index = 30;
      else if (index == 30) index = 60;
      else if (index == 60) index = 120;
      else index = 0;
      config_.frameTargetFps = index;
      mutation.changed = true;
      break;
    }
    case SettingId::VSyncEnabled:
      config_.vSyncEnabled = !config_.vSyncEnabled;
      mutation.changed = true;
      break;
    case SettingId::ProcessPriority: {
      int index = std::clamp(config_.processPriority, 0, 2);
      index += step;
      if (index < 0) index = 2;
      if (index > 2) index = 0;
      if (index != config_.processPriority) {
        config_.processPriority = index;
        mutation.changed = true;
      }
      break;
    }
  }

  return mutation;
}

void MonixApp::CommitSettingMutation(const SettingMutation& mutation) {
  if (!mutation.changed) {
    return;
  }

  if (mutation.clearNotifications) {
    state_.notifications.clear();
  }
  if (mutation.trimHistory) {
    TrimHistoryBuffers();
  }
  if (config_.notificationMaxStack > 0 && static_cast<int>(state_.notifications.size()) > config_.notificationMaxStack) {
    state_.notifications.resize(config_.notificationMaxStack);
  }

  SaveConfig();
  if (mutation.recreateFonts) {
    CreateUiFonts();
  }
  if (mutation.resetFrameTimer) {
    SetFrameTimer();
  }
  if (mutation.requestRefresh) {
    RequestRefresh();
  }

  PushLog(
    L"CONFIG",
    L"INFO",
    mutation.label + L" updated to " + SettingValueText(mutation.id) + L".",
    ColorRole::UserInput,
    L"config",
    L"settings-panel",
    L"live=true"
  );
  SetToast(mutation.label + L" saved");
}

void MonixApp::DestroyUiFonts() {
  tabFont_.reset();
  bodyFont_.reset();
  smallFont_.reset();
  titleFont_.reset();
  logFont_.reset();
  logoFont_.reset();
}

void MonixApp::MeasureFontMetrics() {
  HDC screen = GetDC(nullptr);
  if (!screen) return;
  const auto measure = [&](HFONT font) {
    TEXTMETRICW metrics {};
    HGDIOBJ old = SelectObject(screen, font);
    GetTextMetricsW(screen, &metrics);
    SelectObject(screen, old);
    return metrics.tmHeight + metrics.tmExternalLeading;
  };

  if (bodyFont_) bodyLineHeight_ = measure(bodyFont_.get());
  if (smallFont_) smallLineHeight_ = measure(smallFont_.get());
  if (logFont_) logLineHeight_ = measure(logFont_.get());
  if (logoFont_) logoLineHeight_ = measure(logoFont_.get());
  ReleaseDC(nullptr, screen);
}

void MonixApp::CreateUiFonts() {
  if (IsCoreMonitorThemeActive()) {
    LoadRuntimeAssets();
  }
  DestroyUiFonts();

  const auto scale = [&](int base) {
    return std::max(8, static_cast<int>(base * config_.fontScale));
  };

  const LONG fontCharset = DEFAULT_CHARSET;
  const DWORD quality = IsCoreMonitorThemeActive() ? NONANTIALIASED_QUALITY : ANTIALIASED_QUALITY;
  tabFont_.reset(CreateFontW(-scale(30), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, fontCharset, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, quality, FIXED_PITCH | FF_MODERN, fontFace_.c_str()));
  bodyFont_.reset(CreateFontW(-scale(22), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, fontCharset, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, quality, FIXED_PITCH | FF_MODERN, fontFace_.c_str()));
  smallFont_.reset(CreateFontW(-scale(17), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, fontCharset, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, quality, FIXED_PITCH | FF_MODERN, fontFace_.c_str()));
  titleFont_.reset(CreateFontW(-scale(34), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, fontCharset, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, quality, FIXED_PITCH | FF_MODERN, fontFace_.c_str()));
  logFont_.reset(CreateFontW(-scale(18), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, fontCharset, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, quality, FIXED_PITCH | FF_MODERN, fontFace_.c_str()));
  logoFont_.reset(CreateFontW(-scale(20), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, OEM_CHARSET, OUT_RASTER_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, FIXED_PITCH | FF_MODERN, L"Terminal"));

  MeasureFontMetrics();
}

std::atomic<const char*> g_phase{"INIT"};
std::atomic<DWORD> g_telTid{0};

std::string GetCrashLogPath() {
  char tempPath[MAX_PATH];
  if (GetTempPathA(MAX_PATH, tempPath)) {
    return std::string(tempPath) + "monix_crash.txt";
  }
  return "C:\\Windows\\Temp\\monix_crash.txt";
}

LONG CALLBACK CrashVehHandler(EXCEPTION_POINTERS* ep) {
  if (ep && ep->ExceptionRecord &&
      (ep->ExceptionRecord->ExceptionCode == 0xC0000005 ||
       ep->ExceptionRecord->ExceptionCode == 0xC0000409)) {
    HANDLE h = CreateFileA(GetCrashLogPath().c_str(),
      GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
      OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
      SetFilePointer(h, 0, nullptr, FILE_END);
      char buf[512];
      auto addr = reinterpret_cast<uintptr_t>(ep->ExceptionRecord->ExceptionAddress);
      auto base = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
      auto offset = addr - base;
      const char* phase = g_phase.load();
      DWORD crashTid = GetCurrentThreadId();
      DWORD telTid = g_telTid.load();
      const char* codeName = ep->ExceptionRecord->ExceptionCode == 0xC0000005 ? "ACCESS_VIOLATION" : "STACK_BUFFER_OVERRUN";

      HMODULE faultModule = nullptr;
      GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCSTR>(addr), &faultModule);
      char modName[MAX_PATH] = {};
      if (faultModule) GetModuleFileNameA(faultModule, modName, MAX_PATH);

      int len = snprintf(buf, sizeof(buf), "CRASH code=%s(0x%lX) OFFSET=0x%llx Module=%s Phase=%s FaultAddr=0x%llx CrashTID=%lu TelTID=%lu\n",
        codeName, (unsigned long)ep->ExceptionRecord->ExceptionCode,
        (unsigned long long)offset, modName, phase ? phase : "?",
        (unsigned long long)(ep->ExceptionRecord->ExceptionCode == 0xC0000005
          ? ep->ExceptionRecord->ExceptionInformation[1] : addr),
        (unsigned long)crashTid, (unsigned long)telTid);
      if (len < 0) len = 0;
      if (len >= static_cast<int>(sizeof(buf))) len = static_cast<int>(sizeof(buf)) - 1;
      DWORD written = 0;
      WriteFile(h, buf, static_cast<DWORD>(len), &written, nullptr);
      FlushFileBuffers(h);
      CloseHandle(h);
    }
    return EXCEPTION_CONTINUE_SEARCH;
  }
  return EXCEPTION_CONTINUE_SEARCH;
}

