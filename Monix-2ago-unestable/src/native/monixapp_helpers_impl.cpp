#include "MonixApp_full.hpp"
#include "MonixAppHelpers_full.hpp"





std::string ReadTextFile(const std::filesystem::path& path) {
  std::ifstream input(path, std::ios::binary);
  if (!input) {
    return "";
  }

  std::ostringstream stream;
  stream << input.rdbuf();
  return stream.str();
}

std::string StripUnsupportedShaderDirectives(const std::string& source) {
  std::istringstream input(source);
  std::ostringstream output;
  std::string line;
  bool firstLine = true;
  while (std::getline(input, line)) {
    if (firstLine && line.size() >= 3 &&
        static_cast<unsigned char>(line[0]) == 0xEF &&
        static_cast<unsigned char>(line[1]) == 0xBB &&
        static_cast<unsigned char>(line[2]) == 0xBF) {
      line.erase(0, 3);
    }
    firstLine = false;
    if (line.rfind("#pragma parameter", 0) == 0) {
      continue;
    }
    output << line << "\n";
  }
  return output.str();
}

std::string BuildLottesShaderSource(const std::filesystem::path& path, bool vertexShader) {
  const std::string filtered = StripUnsupportedShaderDirectives(ReadTextFile(path));
  if (filtered.empty()) {
    return "";
  }

  std::ostringstream output;
  // No #version - GLSL 110 compat (AMD compat profile forces all versions to 110)
  output << "#define PARAMETER_UNIFORM 1\n";
  output << (vertexShader ? "#define VERTEX 1\n" : "#define FRAGMENT 1\n");
  output << filtered;
  return output.str();
}

// Load Monix Common GLSL modules (geometry, common, normals) and return them
// as a single string. These are prepended to CRT shaders so they can use
// the Monix curvature, vignette, corner mask, and normal mapping functions.
std::string LoadCommonModules(const std::filesystem::path& rootDir) {
  static std::string cached;
  static std::filesystem::path cachedRootDir;
  static std::atomic<bool> loaded{false};
  if (loaded.load(std::memory_order_acquire) && cachedRootDir == rootDir) return cached;

  auto commonDir = rootDir / "Shaders" / "CRT" / "Common";
  std::ostringstream out;

  // Order matters: geometry first (standalone), common next (uses geometry types),
  // normals last (standalone, for lighting)
  const wchar_t* files[] = {
    L"geometry.glsl",
    L"common.glsl",
    L"normals.glsl"
  };
  for (const auto& f : files) {
    auto path = commonDir / f;
    std::string src = ReadTextFile(path);
    if (!src.empty()) {
      // Convert wchar_t filename to char for ostringstream
      char fname[64];
      size_t n = 0;
      for (const wchar_t* p = f; *p && n < 63; ++p) fname[n++] = static_cast<char>(*p);
      fname[n] = '\0';
      out << "// === " << fname << " ===\n";
      out << src << "\n";
    }
  }
  cached = out.str();
  cachedRootDir = rootDir;
  loaded.store(true, std::memory_order_release);
  return cached;
}

// Prepend Common modules to a fragment shader source.
// Inserts modules after the #version line (or at the start if no #version).
std::string PrependCommonModules(const std::string& shaderSource,
                                 const std::filesystem::path& rootDir) {
  std::string modules = LoadCommonModules(rootDir);
  if (modules.empty()) return shaderSource;

  // Find where #version ends (first newline after #version)
  std::string versionPrefix;
  std::string rest = shaderSource;
  auto pos = shaderSource.find("#version");
  if (pos != std::string::npos) {
    auto eol = shaderSource.find('\n', pos);
    if (eol != std::string::npos) {
      versionPrefix = shaderSource.substr(0, eol + 1);
      rest = shaderSource.substr(eol + 1);
    }
  }
  return versionPrefix + "// --- Monix Common Modules ---\n" + modules + "\n" + rest;
}

std::wstring JoinPathForCommand(const std::filesystem::path& path) {
  return L"\"" + path.wstring() + L"\"";
}



static std::wstring FormatIpv4(DWORD address) {
  IN_ADDR addr {};
  addr.S_un.S_addr = address;
  char buffer[INET_ADDRSTRLEN] {};
  if (!inet_ntop(AF_INET, &addr, buffer, static_cast<DWORD>(sizeof(buffer)))) {
    return L"0.0.0.0";
  }
  return Utf8ToWide(buffer);
}

std::array<std::wstring, 8> IntroLogo() {
  return {
    L" ██████   ██████                      ███             ",
    L"░░██████ ██████                      ░░░              ",
    L" ░███░█████░███   ██████  ████████   ████  █████ █████",
    L" ░███░░███ ░███  ███░░███░░███░░███ ░░███ ░░███ ░░███ ",
    L" ░███ ░░░  ░███ ░███ ░███ ░███ ░███  ░███  ░░░█████░  ",
    L" ░███      ░███ ░███ ░███ ░███ ░███  ░███   ███░░░███ ",
    L" █████     █████░░██████  ████ █████ █████ █████ █████",
    L"░░░░░     ░░░░░  ░░░░░░  ░░░░ ░░░░░ ░░░░░ ░░░░░ ░░░░░ "
  };
}

const std::array<SettingId, 10>& RuntimeSettings() {
  static const std::array<SettingId, 10> settings {
    SettingId::TelemetryIntervalMs,
    SettingId::FrameIntervalMs,
    SettingId::FontScale,
    SettingId::IntroEnabled,
    SettingId::NotificationsEnabled,
    SettingId::SoundEnabled,
    SettingId::NotificationDurationMs,
    SettingId::NotificationMaxStack,
    SettingId::AnalyticsHistoryEnabled,
    SettingId::HistoryCapacity
  };
  return settings;
}

const std::array<SettingId, 10>& LoggingSettings() {
  static const std::array<SettingId, 10> settings {
    SettingId::LogVisibleLines,
    SettingId::LogLevel,
    SettingId::LogViewMode,
    SettingId::LogMilliseconds,
    SettingId::LogJsonEnabled,
    SettingId::LogPlainEnabled,
    SettingId::LogFlushIntervalMs,
    SettingId::LogRetentionDays,
    SettingId::LogDeduplicate,
    SettingId::PauseLiveLogs
  };
  return settings;
}

const std::array<SettingId, 11>& FullCrtSettings() {
  static const std::array<SettingId, 11> settings {
    SettingId::CrtEnabled,
    SettingId::CrtCurvatureStrength,
    SettingId::CrtScanlineIntensity,
    SettingId::CrtScanlineSpacing,
    SettingId::CrtChromaticAberration,
    SettingId::CrtPhosphorGlow,
    SettingId::CrtFlickerAmount,
    SettingId::CrtNoiseAmount,
    SettingId::CrtVignetteStrength,
    SettingId::CrtSharpness,
    SettingId::CrtGhostOffset
  };
  return settings;
}

const std::array<SettingId, 5>& AdvancedCrtSettings() {
  static const std::array<SettingId, 5> settings {
    SettingId::CrtRgbShift,
    SettingId::CrtGrain,
    SettingId::CrtJitter,
    SettingId::CrtSubpixelMode,
    SettingId::CrtBloom
  };
  return settings;
}

const std::array<SettingId, 3>& BurnInSettings() {
  static const std::array<SettingId, 3> settings {
    SettingId::CrtBurnInEnabled,
    SettingId::CrtBurnInIntensity,
    SettingId::CrtBurnInDecayRate
  };
  return settings;
}

const std::array<SettingId, 6>& BorderSettings() {
  static const std::array<SettingId, 6> settings {
    SettingId::BorderEnabled,
    SettingId::BorderImagePreset,
    SettingId::BorderChromaKeyR,
    SettingId::BorderChromaKeyG,
    SettingId::BorderChromaKeyB,
    SettingId::BorderChromaKeyTolerance
  };
  return settings;
}

const std::array<SettingId, 3>& IntroAnimSettings() {
  static const std::array<SettingId, 3> settings {
    SettingId::IntroStepPx,
    SettingId::IntroHoldMs,
    SettingId::IntroCreditDelayMs
  };
  return settings;
}

const std::array<SettingId, 2>& ThemeSettings() {
  static const std::array<SettingId, 2> settings {
    SettingId::AccentColorPreset,
    SettingId::FontFaceIndex
  };
  return settings;
}

const std::array<SettingId, 4>& WindowStartupSettings() {
  static const std::array<SettingId, 4> settings {
    SettingId::DefaultTab,
    SettingId::MinimizeToTray,
    SettingId::StartMaximized,
    SettingId::SaveWindowPosition
  };
  return settings;
}

const std::array<SettingId, 2>& HotkeySettings() {
  static const std::array<SettingId, 2> settings {
    SettingId::HotkeyToggleCrt,
    SettingId::HotkeyReloadConfig
  };
  return settings;
}

const std::array<SettingId, 4>& ColorCorrectionSettings() {
  static const std::array<SettingId, 4> settings {
    SettingId::CrtBrightness,
    SettingId::CrtContrast,
    SettingId::CrtSaturation,
    SettingId::CrtGamma
  };
  return settings;
}

const std::array<SettingId, 2>& ScanlineStyleSettings() {
  static const std::array<SettingId, 2> settings {
    SettingId::CrtScanlineMode,
    SettingId::CrtInterlace
  };
  return settings;
}

const std::array<SettingId, 3>& GeneralExtendedSettings() {
  static const std::array<SettingId, 3> settings {
    SettingId::Language,
    SettingId::ShowFps,
    SettingId::WindowOpacity
  };
  return settings;
}

const std::array<SettingId, 3>& SystemExtendedSettings() {
  static const std::array<SettingId, 3> settings {
    SettingId::AlwaysOnTop,
    SettingId::StartWithWindows,
    SettingId::ThemeMode
  };
  return settings;
}

const std::array<SettingId, 3>& PerformanceSettings() {
  static const std::array<SettingId, 3> settings {
    SettingId::FrameTargetFps,
    SettingId::VSyncEnabled,
    SettingId::ProcessPriority
  };
  return settings;
}

const std::array<SettingId, 71>& EditableSettings() {
  static const std::array<SettingId, 71> settings {
    SettingId::TelemetryIntervalMs,
    SettingId::FrameIntervalMs,
    SettingId::FontScale,
    SettingId::IntroEnabled,
    SettingId::IntroStepPx,
    SettingId::IntroHoldMs,
    SettingId::IntroCreditDelayMs,
    SettingId::NotificationsEnabled,
    SettingId::SoundEnabled,
    SettingId::NotificationDurationMs,
    SettingId::NotificationMaxStack,
    SettingId::AnalyticsHistoryEnabled,
    SettingId::HistoryCapacity,
    SettingId::LogVisibleLines,
    SettingId::LogLevel,
    SettingId::LogViewMode,
    SettingId::LogMilliseconds,
    SettingId::LogJsonEnabled,
    SettingId::LogPlainEnabled,
    SettingId::LogFlushIntervalMs,
    SettingId::LogRetentionDays,
    SettingId::LogDeduplicate,
    SettingId::PauseLiveLogs,
    SettingId::CrtEnabled,
    SettingId::CrtCurvatureStrength,
    SettingId::CrtScanlineIntensity,
    SettingId::CrtScanlineSpacing,
    SettingId::CrtChromaticAberration,
    SettingId::CrtPhosphorGlow,
    SettingId::CrtFlickerAmount,
    SettingId::CrtNoiseAmount,
    SettingId::CrtVignetteStrength,
    SettingId::CrtSharpness,
    SettingId::CrtGhostOffset,
    SettingId::CrtRgbShift,
    SettingId::CrtGrain,
    SettingId::CrtJitter,
    SettingId::CrtSubpixelMode,
    SettingId::CrtBloom,
    SettingId::CrtBurnInEnabled,
    SettingId::CrtBurnInIntensity,
    SettingId::CrtBurnInDecayRate,
    SettingId::BorderEnabled,
    SettingId::BorderChromaKeyR,
    SettingId::BorderChromaKeyG,
    SettingId::BorderChromaKeyB,
    SettingId::BorderChromaKeyTolerance,
    SettingId::BorderImagePreset,
    SettingId::AccentColorPreset,
    SettingId::FontFaceIndex,
    SettingId::DefaultTab,
    SettingId::MinimizeToTray,
    SettingId::StartMaximized,
    SettingId::SaveWindowPosition,
    SettingId::AlwaysOnTop,
    SettingId::StartWithWindows,
    SettingId::ThemeMode,
    SettingId::HotkeyToggleCrt,
    SettingId::HotkeyReloadConfig,
    SettingId::CrtBrightness,
    SettingId::CrtContrast,
    SettingId::CrtSaturation,
    SettingId::CrtGamma,
    SettingId::CrtScanlineMode,
    SettingId::CrtInterlace,
    SettingId::Language,
    SettingId::ShowFps,
    SettingId::WindowOpacity,
    SettingId::FrameTargetFps,
    SettingId::VSyncEnabled,
    SettingId::ProcessPriority
  };
  return settings;
}

