#include "SettingSerializer.hpp"
#include "../../themes/Shared/ThemeCatalog.hpp"
#include "../registry/SettingDefs.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <unordered_map>

namespace monix {

namespace {

const SettingDef* FindSettingDefByConfigKey(const std::string& key) {
  static const std::unordered_map<std::string, const SettingDef*> definitionsByKey = [] {
    std::unordered_map<std::string, const SettingDef*> index;
    index.reserve(kSettingCount);
    for (const SettingDef& def : GetSettingsRegistry()) {
      if (def.configKey) {
        index.emplace(def.configKey, &def);
      }
    }
    return index;
  }();

  const auto it = definitionsByKey.find(key);
  return it == definitionsByKey.end() ? nullptr : it->second;
}

}  // namespace

bool RegistryLoadSetting(const std::string& key, const std::string& rawValue, Config& config) {
  const SettingDef* const def = FindSettingDefByConfigKey(key);
  if (!def) return false;
  std::string clampedValue = rawValue;
  if (def->type == SettingType::Double || def->type == SettingType::Int ||
      def->type == SettingType::UInt) {
    double numeric = 0.0;
    bool parsed = false;
    if (def->type == SettingType::Double) {
      parsed = TryParseDouble(rawValue, numeric);
      if (parsed && !std::isfinite(numeric)) return false;
    } else if (def->type == SettingType::Int) {
      int signedValue = 0;
      unsigned int unsignedValue = 0;
      if (TryParseInt(rawValue, signedValue)) {
        parsed = true;
        numeric = static_cast<double>(signedValue);
      } else if (TryParseUInt(rawValue, unsignedValue)) {
        parsed = true;
        numeric = static_cast<double>(unsignedValue);
      }
    } else {
      unsigned int unsignedValue = 0;
      int signedValue = 0;
      if (TryParseUInt(rawValue, unsignedValue)) {
        parsed = true;
        numeric = static_cast<double>(unsignedValue);
      } else if (TryParseInt(rawValue, signedValue)) {
        parsed = true;
        numeric = static_cast<double>(signedValue);
      }
    }
    if (parsed && def->rangeMax > def->rangeMin) {
      const double clamped = std::clamp(numeric, def->rangeMin, def->rangeMax);
      if (clamped != numeric) {
        if (def->type == SettingType::Double) {
          char buf[32];
          snprintf(buf, sizeof(buf), "%.10g", clamped);
          clampedValue = buf;
        } else {
          clampedValue = std::to_string(static_cast<long long>(clamped));
        }
      }
    }
  }
  const std::string& value = clampedValue;
  switch (def->id) {
    case SettingId::TelemetryIntervalMs: {
      unsigned int v;
      if (TryParseUInt(value, v)) { config.telemetryIntervalMs = v; return true; }
      return false;
    }
    case SettingId::FrameIntervalMs: {
      unsigned int v;
      if (TryParseUInt(value, v)) { config.frameIntervalMs = v; return true; }
      return false;
    }
    case SettingId::FontScale: {
      double d;
      if (TryParseDouble(value, d)) { config.fontScale = d; return true; }
      return false;
    }
    case SettingId::IntroEnabled: {
      bool b;
      if (TryParseBool(value, b)) { config.introEnabled = b; return true; }
      return false;
    }
    case SettingId::NotificationsEnabled: {
      bool b;
      if (TryParseBool(value, b)) { config.notificationsEnabled = b; return true; }
      return false;
    }
    case SettingId::SoundEnabled: {
      bool b;
      if (TryParseBool(value, b)) { config.soundEnabled = b; return true; }
      return false;
    }
    case SettingId::NotificationDurationMs: {
      unsigned int v;
      if (TryParseUInt(value, v)) { config.notificationDurationMs = v; return true; }
      return false;
    }
    case SettingId::NotificationMaxStack: {
      int v;
      if (TryParseInt(value, v)) { config.notificationMaxStack = v; return true; }
      return false;
    }
    case SettingId::AnalyticsHistoryEnabled: {
      bool b;
      if (TryParseBool(value, b)) { config.analyticsHistoryEnabled = b; return true; }
      return false;
    }
    case SettingId::HistoryCapacity: {
      int v;
      if (TryParseInt(value, v)) { config.historyCapacity = v; return true; }
      return false;
    }
    case SettingId::LogVisibleLines: {
      int v;
      if (TryParseInt(value, v)) { config.logVisibleLines = v; return true; }
      return false;
    }
    case SettingId::LogLevel: {
      int v;
      if (TryParseInt(value, v)) { config.logLevel = static_cast<LogLevel>(std::clamp(v, 0, 4)); return true; }
      return false;
    }
    case SettingId::LogViewMode: {
      int v;
      if (TryParseInt(value, v)) { config.logViewMode = static_cast<LogViewMode>(std::clamp(v, 0, 2)); return true; }
      return false;
    }
    case SettingId::LogMilliseconds: {
      bool b;
      if (TryParseBool(value, b)) { config.logMilliseconds = b; return true; }
      return false;
    }
    case SettingId::LogJsonEnabled: {
      bool b;
      if (TryParseBool(value, b)) { config.logJsonEnabled = b; return true; }
      return false;
    }
    case SettingId::LogPlainEnabled: {
      bool b;
      if (TryParseBool(value, b)) { config.logPlainEnabled = b; return true; }
      return false;
    }
    case SettingId::LogFlushIntervalMs: {
      unsigned int v;
      if (TryParseUInt(value, v)) { config.logFlushIntervalMs = v; return true; }
      return false;
    }
    case SettingId::LogRetentionDays: {
      unsigned int v;
      if (TryParseUInt(value, v)) { config.logRetentionDays = v; return true; }
      return false;
    }
    case SettingId::LogDeduplicate: {
      bool b;
      if (TryParseBool(value, b)) { config.logDeduplicate = b; return true; }
      return false;
    }
    case SettingId::PauseLiveLogs: {
      bool b;
      if (TryParseBool(value, b)) { config.pauseLiveLogs = b; return true; }
      return false;
    }
    case SettingId::CrtEnabled: {
      bool b;
      if (TryParseBool(value, b)) { config.crtEnabled = b; return true; }
      return false;
    }
    case SettingId::CrtCurvatureStrength: {
      double d;
      if (TryParseDouble(value, d)) { config.crtCurvatureStrength = d; return true; }
      return false;
    }
    case SettingId::CrtScanlineIntensity: {
      double d;
      if (TryParseDouble(value, d)) { config.crtScanlineIntensity = d; return true; }
      return false;
    }
    case SettingId::CrtScanlineSpacing: {
      int v;
      if (TryParseInt(value, v)) { config.crtScanlineSpacing = v; return true; }
      return false;
    }
    case SettingId::CrtChromaticAberration: {
      double d;
      if (TryParseDouble(value, d)) { config.crtChromaticAberration = d; return true; }
      return false;
    }
    case SettingId::CrtPhosphorGlow: {
      double d;
      if (TryParseDouble(value, d)) { config.crtPhosphorGlow = d; return true; }
      return false;
    }
    case SettingId::CrtFlickerAmount: {
      double d;
      if (TryParseDouble(value, d)) { config.crtFlickerAmount = d; return true; }
      return false;
    }
    case SettingId::CrtNoiseAmount: {
      double d;
      if (TryParseDouble(value, d)) { config.crtNoiseAmount = d; return true; }
      return false;
    }
    case SettingId::CrtVignetteStrength: {
      double d;
      if (TryParseDouble(value, d)) { config.crtVignetteStrength = d; return true; }
      return false;
    }
    case SettingId::CrtSharpness: {
      double d;
      if (TryParseDouble(value, d)) { config.crtSharpness = d; return true; }
      return false;
    }
    case SettingId::CrtGhostOffset: {
      int v;
      if (TryParseInt(value, v)) { config.crtGhostOffset = v; return true; }
      return false;
    }
    case SettingId::IntroStepPx: {
      int v;
      if (TryParseInt(value, v)) { config.introStepPx = v; return true; }
      return false;
    }
    case SettingId::IntroHoldMs: {
      unsigned int v;
      if (TryParseUInt(value, v)) { config.introHoldMs = v; return true; }
      return false;
    }
    case SettingId::IntroCreditDelayMs: {
      unsigned int v;
      if (TryParseUInt(value, v)) { config.introCreditDelayMs = v; return true; }
      return false;
    }
    case SettingId::BorderEnabled: {
      bool b;
      if (TryParseBool(value, b)) { config.borderEnabled = b; return true; }
      return false;
    }
    case SettingId::BorderChromaKeyR: {
      double d;
      if (TryParseDouble(value, d)) { config.borderChromaKeyR = d; return true; }
      return false;
    }
    case SettingId::BorderChromaKeyG: {
      double d;
      if (TryParseDouble(value, d)) { config.borderChromaKeyG = d; return true; }
      return false;
    }
    case SettingId::BorderChromaKeyB: {
      double d;
      if (TryParseDouble(value, d)) { config.borderChromaKeyB = d; return true; }
      return false;
    }
    case SettingId::BorderChromaKeyTolerance: {
      double d;
      if (TryParseDouble(value, d)) { config.borderChromaKeyTolerance = d; return true; }
      return false;
    }
    case SettingId::CrtRgbShift: {
      double d;
      if (TryParseDouble(value, d)) { config.crtRgbShift = d; return true; }
      return false;
    }
    case SettingId::CrtGrain: {
      double d;
      if (TryParseDouble(value, d)) { config.crtGrain = d; return true; }
      return false;
    }
    case SettingId::CrtJitter: {
      double d;
      if (TryParseDouble(value, d)) { config.crtJitter = d; return true; }
      return false;
    }
    case SettingId::CrtSubpixelMode: {
      double d;
      if (TryParseDouble(value, d)) { config.crtSubpixelMode = d; return true; }
      return false;
    }
    case SettingId::CrtBloom: {
      double d;
      if (TryParseDouble(value, d)) { config.crtBloom = d; return true; }
      return false;
    }
    case SettingId::CrtBurnInEnabled: {
      bool b;
      if (TryParseBool(value, b)) { config.crtBurnInEnabled = b; return true; }
      return false;
    }
    case SettingId::CrtBurnInIntensity: {
      double d;
      if (TryParseDouble(value, d)) { config.crtBurnInIntensity = d; return true; }
      return false;
    }
    case SettingId::CrtBurnInDecayRate: {
      double d;
      if (TryParseDouble(value, d)) { config.crtBurnInDecayRate = d; return true; }
      return false;
    }
    case SettingId::AccentColorPreset: {
      int v;
      if (TryParseInt(value, v)) { config.accentColorPreset = std::clamp(v, 0, 5); return true; }
      return false;
    }
    case SettingId::FontFaceIndex: {
      int v;
      if (TryParseInt(value, v)) { config.fontFaceIndex = (std::max)(0, v); return true; }
      return false;
    }
    case SettingId::DefaultTab: {
      int v;
      if (TryParseInt(value, v)) { config.defaultTab = std::clamp(v, 0, 5); return true; }
      return false;
    }
    case SettingId::MinimizeToTray: {
      bool b;
      if (TryParseBool(value, b)) { config.minimizeToTray = b; return true; }
      return false;
    }
    case SettingId::StartMaximized: {
      bool b;
      if (TryParseBool(value, b)) { config.startMaximized = b; return true; }
      return false;
    }
    case SettingId::SaveWindowPosition: {
      bool b;
      if (TryParseBool(value, b)) { config.saveWindowPosition = b; return true; }
      return false;
    }
    case SettingId::HotkeyToggleCrt: {
      int v;
      if (TryParseInt(value, v)) { config.hotkeyToggleCrt = v; return true; }
      return false;
    }
    case SettingId::HotkeyReloadConfig: {
      int v;
      if (TryParseInt(value, v)) { config.hotkeyReloadConfig = v; return true; }
      return false;
    }
    case SettingId::CrtBrightness: {
      double d;
      if (TryParseDouble(value, d)) { config.crtBrightness = d; return true; }
      return false;
    }
    case SettingId::CrtContrast: {
      double d;
      if (TryParseDouble(value, d)) { config.crtContrast = d; return true; }
      return false;
    }
    case SettingId::CrtSaturation: {
      double d;
      if (TryParseDouble(value, d)) { config.crtSaturation = d; return true; }
      return false;
    }
    case SettingId::CrtGamma: {
      double d;
      if (TryParseDouble(value, d)) { config.crtGamma = d; return true; }
      return false;
    }
    case SettingId::CrtScanlineMode: {
      int v;
      if (TryParseInt(value, v)) { config.crtScanlineMode = std::clamp(v, 0, 2); return true; }
      return false;
    }
    case SettingId::CrtInterlace: {
      bool b;
      if (TryParseBool(value, b)) { config.crtInterlace = b; return true; }
      return false;
    }
    case SettingId::BorderImagePreset: {
      int v;
      if (TryParseInt(value, v)) { config.borderImagePreset = std::clamp(v, 0, 2); return true; }
      return false;
    }
    case SettingId::Language: {
      int v;
      if (TryParseInt(value, v)) { config.language = std::clamp(v, 0, 2); return true; }
      return false;
    }
    case SettingId::ShowFps: {
      bool b;
      if (TryParseBool(value, b)) { config.showFps = b; return true; }
      return false;
    }
    case SettingId::WindowOpacity: {
      double d;
      if (TryParseDouble(value, d)) { config.windowOpacity = d; return true; }
      return false;
    }
    case SettingId::AlwaysOnTop: {
      bool b;
      if (TryParseBool(value, b)) { config.alwaysOnTop = b; return true; }
      return false;
    }
    case SettingId::StartWithWindows: {
      bool b;
      if (TryParseBool(value, b)) { config.startWithWindows = b; return true; }
      return false;
    }
    case SettingId::ThemeMode: {
      int v;
      if (TryParseInt(value, v)) { config.themeMode = std::clamp(v, 0, ui::kThemeModeMax); return true; }
      return false;
    }
    case SettingId::FrameTargetFps: {
      int v;
      if (TryParseInt(value, v)) { config.frameTargetFps = std::clamp(v, 0, 240); return true; }
      return false;
    }
    case SettingId::VSyncEnabled: {
      bool b;
      if (TryParseBool(value, b)) { config.vSyncEnabled = b; return true; }
      return false;
    }
    case SettingId::ProcessPriority: {
      int v;
      if (TryParseInt(value, v)) { config.processPriority = std::clamp(v, 0, 2); return true; }
      return false;
    }
    case SettingId::RelayEnabled: {
      bool b;
      if (TryParseBool(value, b)) { config.relayEnabled = b; return true; }
      return false;
    }
    default: break;
  }
  return false;
}

}  // namespace monix
