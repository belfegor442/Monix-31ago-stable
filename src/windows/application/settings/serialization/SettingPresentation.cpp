#include "SettingSerializer.hpp"
#include "../registry/SettingDefs.hpp"
#include "../../themes/Shared/ThemeCatalog.hpp"

#include <cstdio>
#include <string>

namespace monix {

std::wstring RegistrySettingLabel(SettingId id) {
  const SettingDef* def = FindSettingDef(id);
  if (!def) return L"";
  return def->label ? def->label : L"";
}

std::wstring RegistrySettingValueText(SettingId id, const Config& config) {
  const SettingDef* def = FindSettingDef(id);
  if (!def) return L"";
  switch (id) {
    case SettingId::TelemetryIntervalMs: {
      return std::to_wstring(static_cast<unsigned int>(config.telemetryIntervalMs)) + L" ms";
    }
    case SettingId::FrameIntervalMs: {
      return std::to_wstring(static_cast<unsigned int>(config.frameIntervalMs)) + L" ms";
    }
    case SettingId::FontScale: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.2f", static_cast<double>(config.fontScale)); return buf; }
    }
    case SettingId::IntroEnabled: {
      return config.introEnabled ? L"YES" : L"NO";
    }
    case SettingId::NotificationsEnabled: {
      return config.notificationsEnabled ? L"YES" : L"NO";
    }
    case SettingId::SoundEnabled: {
      return config.soundEnabled ? L"YES" : L"NO";
    }
    case SettingId::NotificationDurationMs: {
      return std::to_wstring(static_cast<unsigned int>(config.notificationDurationMs)) + L" ms";
    }
    case SettingId::NotificationMaxStack: {
      return std::to_wstring(static_cast<int>(config.notificationMaxStack));
    }
    case SettingId::AnalyticsHistoryEnabled: {
      return config.analyticsHistoryEnabled ? L"YES" : L"NO";
    }
    case SettingId::HistoryCapacity: {
      return std::to_wstring(static_cast<int>(config.historyCapacity));
    }
    case SettingId::LogVisibleLines: {
      return std::to_wstring(static_cast<int>(config.logVisibleLines));
    }
    case SettingId::LogLevel: {
      switch (config.logLevel) {
        case LogLevel::Debug:    return L"DEBUG";
        case LogLevel::Info:     return L"INFO";
        case LogLevel::Warn:     return L"WARN";
        case LogLevel::Error:    return L"ERROR";
        case LogLevel::Critical: return L"CRITICAL";
      }
      return L"DEBUG";
    }
    case SettingId::LogViewMode: {
      switch (config.logViewMode) {
        case LogViewMode::Timeline:    return L"Timeline";
        case LogViewMode::Structured:  return L"Structured";
        case LogViewMode::Compact:     return L"Compact";
      }
      return L"Structured";
    }
    case SettingId::LogMilliseconds: {
      return config.logMilliseconds ? L"YES" : L"NO";
    }
    case SettingId::LogJsonEnabled: {
      return config.logJsonEnabled ? L"YES" : L"NO";
    }
    case SettingId::LogPlainEnabled: {
      return config.logPlainEnabled ? L"YES" : L"NO";
    }
    case SettingId::LogFlushIntervalMs: {
      return std::to_wstring(static_cast<unsigned int>(config.logFlushIntervalMs)) + L" ms";
    }
    case SettingId::LogRetentionDays: {
      return std::to_wstring(static_cast<unsigned int>(config.logRetentionDays)) + L" days";
    }
    case SettingId::LogDeduplicate: {
      return config.logDeduplicate ? L"YES" : L"NO";
    }
    case SettingId::PauseLiveLogs: {
      return config.pauseLiveLogs ? L"YES" : L"NO";
    }
    case SettingId::CrtEnabled: {
      return config.crtEnabled ? L"YES" : L"NO";
    }
    case SettingId::CrtCurvatureStrength: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.crtCurvatureStrength)); return buf; }
    }
    case SettingId::CrtScanlineIntensity: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.crtScanlineIntensity)); return buf; }
    }
    case SettingId::CrtScanlineSpacing: {
      return std::to_wstring(static_cast<int>(config.crtScanlineSpacing));
    }
    case SettingId::CrtChromaticAberration: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.crtChromaticAberration)); return buf; }
    }
    case SettingId::CrtPhosphorGlow: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.crtPhosphorGlow)); return buf; }
    }
    case SettingId::CrtFlickerAmount: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.crtFlickerAmount)); return buf; }
    }
    case SettingId::CrtNoiseAmount: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.crtNoiseAmount)); return buf; }
    }
    case SettingId::CrtVignetteStrength: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.crtVignetteStrength)); return buf; }
    }
    case SettingId::CrtSharpness: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.crtSharpness)); return buf; }
    }
    case SettingId::CrtGhostOffset: {
      return std::to_wstring(static_cast<int>(config.crtGhostOffset));
    }
    case SettingId::IntroStepPx: {
      return std::to_wstring(static_cast<int>(config.introStepPx)) + L" px";
    }
    case SettingId::IntroHoldMs: {
      return std::to_wstring(static_cast<unsigned int>(config.introHoldMs)) + L" ms";
    }
    case SettingId::IntroCreditDelayMs: {
      return std::to_wstring(static_cast<unsigned int>(config.introCreditDelayMs)) + L" ms";
    }
    case SettingId::BorderEnabled: {
      return config.borderEnabled ? L"YES" : L"NO";
    }
    case SettingId::BorderChromaKeyR: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.borderChromaKeyR)); return buf; }
    }
    case SettingId::BorderChromaKeyG: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.borderChromaKeyG)); return buf; }
    }
    case SettingId::BorderChromaKeyB: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.borderChromaKeyB)); return buf; }
    }
    case SettingId::BorderChromaKeyTolerance: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.borderChromaKeyTolerance)); return buf; }
    }
    case SettingId::CrtRgbShift: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.crtRgbShift)); return buf; }
    }
    case SettingId::CrtGrain: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.crtGrain)); return buf; }
    }
    case SettingId::CrtJitter: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.crtJitter)); return buf; }
    }
    case SettingId::CrtSubpixelMode: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.crtSubpixelMode)); return buf; }
    }
    case SettingId::CrtBloom: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.crtBloom)); return buf; }
    }
    case SettingId::CrtBurnInEnabled: {
      return config.crtBurnInEnabled ? L"YES" : L"NO";
    }
    case SettingId::CrtBurnInIntensity: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.crtBurnInIntensity)); return buf; }
    }
    case SettingId::CrtBurnInDecayRate: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.2f", static_cast<double>(config.crtBurnInDecayRate)); return buf; }
    }
    case SettingId::AccentColorPreset: {
      const wchar_t* const* names = GetAccentColorNames();
      if (static_cast<int>(config.accentColorPreset) >= 0 && static_cast<int>(config.accentColorPreset) < 6)
        return names[static_cast<int>(config.accentColorPreset)];
      return L"UNKNOWN";
    }
    case SettingId::FontFaceIndex: {
      return std::to_wstring(config.fontFaceIndex);
    }
    case SettingId::DefaultTab: {
      const wchar_t* const* names = GetDefaultTabNames();
      if (static_cast<int>(config.defaultTab) >= 0 && static_cast<int>(config.defaultTab) < 6)
        return names[static_cast<int>(config.defaultTab)];
      return L"UNKNOWN";
    }
    case SettingId::MinimizeToTray: {
      return config.minimizeToTray ? L"YES" : L"NO";
    }
    case SettingId::StartMaximized: {
      return config.startMaximized ? L"YES" : L"NO";
    }
    case SettingId::SaveWindowPosition: {
      return config.saveWindowPosition ? L"YES" : L"NO";
    }
    case SettingId::HotkeyToggleCrt: {
      if (config.hotkeyToggleCrt == 0) return L"NONE";
      { wchar_t buf[32]; swprintf_s(buf, L"VK 0x%02X", static_cast<unsigned int>(config.hotkeyToggleCrt)); return buf; }
    }
    case SettingId::HotkeyReloadConfig: {
      if (config.hotkeyReloadConfig == 0) return L"NONE";
      { wchar_t buf[32]; swprintf_s(buf, L"VK 0x%02X", static_cast<unsigned int>(config.hotkeyReloadConfig)); return buf; }
    }
    case SettingId::CrtBrightness: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.2f", static_cast<double>(config.crtBrightness)); return buf; }
    }
    case SettingId::CrtContrast: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.2f", static_cast<double>(config.crtContrast)); return buf; }
    }
    case SettingId::CrtSaturation: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.2f", static_cast<double>(config.crtSaturation)); return buf; }
    }
    case SettingId::CrtGamma: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.2f", static_cast<double>(config.crtGamma)); return buf; }
    }
    case SettingId::CrtScanlineMode: {
      const wchar_t* const* names = GetCrtScanlineModeNames();
      if (static_cast<int>(config.crtScanlineMode) >= 0 && static_cast<int>(config.crtScanlineMode) < 3)
        return names[static_cast<int>(config.crtScanlineMode)];
      return L"UNKNOWN";
    }
    case SettingId::CrtInterlace: {
      return config.crtInterlace ? L"YES" : L"NO";
    }
    case SettingId::BorderImagePreset: {
      const wchar_t* const* names = GetBorderImagePresetNames();
      if (static_cast<int>(config.borderImagePreset) >= 0 && static_cast<int>(config.borderImagePreset) < 3)
        return names[static_cast<int>(config.borderImagePreset)];
      return L"UNKNOWN";
    }
    case SettingId::Language: {
      const wchar_t* const* names = GetLanguageNames();
      if (static_cast<int>(config.language) >= 0 && static_cast<int>(config.language) < 3)
        return names[static_cast<int>(config.language)];
      return L"UNKNOWN";
    }
    case SettingId::ShowFps: {
      return config.showFps ? L"YES" : L"NO";
    }
    case SettingId::WindowOpacity: {
      { wchar_t buf[64]; swprintf_s(buf, L"%.3f", static_cast<double>(config.windowOpacity)); return buf; }
    }
    case SettingId::AlwaysOnTop: {
      return config.alwaysOnTop ? L"YES" : L"NO";
    }
    case SettingId::StartWithWindows: {
      return config.startWithWindows ? L"YES" : L"NO";
    }
    case SettingId::ThemeMode: {
      const wchar_t* const* names = GetThemeModeNames();
      if (static_cast<int>(config.themeMode) >= 0 && static_cast<int>(config.themeMode) <= ui::kThemeModeMax)
        return names[static_cast<int>(config.themeMode)];
      return L"UNKNOWN";
    }
    case SettingId::FrameTargetFps: {
      if (config.frameTargetFps == 0) return L"VSYNC";
      return std::to_wstring(config.frameTargetFps) + L" FPS";
    }
    case SettingId::VSyncEnabled: {
      return config.vSyncEnabled ? L"YES" : L"NO";
    }
    case SettingId::ProcessPriority: {
      const wchar_t* const* names = GetProcessPriorityNames();
      if (static_cast<int>(config.processPriority) >= 0 && static_cast<int>(config.processPriority) < 3)
        return names[static_cast<int>(config.processPriority)];
      return L"UNKNOWN";
    }
    case SettingId::RelayEnabled: {
      return config.relayEnabled ? L"YES" : L"NO";
    }
    default: break;
  }
  return L"";
}

}  // namespace monix
