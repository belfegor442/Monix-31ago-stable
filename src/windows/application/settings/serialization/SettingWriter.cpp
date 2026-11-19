#include "SettingSerializer.hpp"
#include "../registry/SettingDefs.hpp"

#include <ostream>

namespace monix {

bool RegistrySaveSetting(SettingId id, const Config& config, std::ostream& output) {
  const SettingDef* def = FindSettingDef(id);
  if (!def) return false;
  switch (id) {
    case SettingId::TelemetryIntervalMs: {
      output << "delay_ms=" << static_cast<unsigned int>(config.telemetryIntervalMs) << "\n";
      return true;
    }
    case SettingId::FrameIntervalMs: {
      output << "frame_interval_ms=" << static_cast<unsigned int>(config.frameIntervalMs) << "\n";
      return true;
    }
    case SettingId::FontScale: {
      output << "font_scale=" << config.fontScale << "\n";
      return true;
    }
    case SettingId::IntroEnabled: {
      output << "intro_enabled=" << (config.introEnabled ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::NotificationsEnabled: {
      output << "notifications_enabled=" << (config.notificationsEnabled ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::SoundEnabled: {
      output << "sound_enabled=" << (config.soundEnabled ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::NotificationDurationMs: {
      output << "notification_duration_ms=" << static_cast<unsigned int>(config.notificationDurationMs) << "\n";
      return true;
    }
    case SettingId::NotificationMaxStack: {
      output << "notification_max_stack=" << static_cast<int>(config.notificationMaxStack) << "\n";
      return true;
    }
    case SettingId::AnalyticsHistoryEnabled: {
      output << "analytics_history_enabled=" << (config.analyticsHistoryEnabled ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::HistoryCapacity: {
      output << "history_capacity=" << static_cast<int>(config.historyCapacity) << "\n";
      return true;
    }
    case SettingId::LogVisibleLines: {
      output << "log_visible_lines=" << static_cast<int>(config.logVisibleLines) << "\n";
      return true;
    }
    case SettingId::LogLevel: {
      output << "log_level=" << static_cast<int>(config.logLevel) << "\n";
      return true;
    }
    case SettingId::LogViewMode: {
      output << "log_view=" << static_cast<int>(config.logViewMode) << "\n";
      return true;
    }
    case SettingId::LogMilliseconds: {
      output << "log_milliseconds=" << (config.logMilliseconds ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::LogJsonEnabled: {
      output << "log_json_enabled=" << (config.logJsonEnabled ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::LogPlainEnabled: {
      output << "log_plain_enabled=" << (config.logPlainEnabled ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::LogFlushIntervalMs: {
      output << "log_flush_interval_ms=" << static_cast<unsigned int>(config.logFlushIntervalMs) << "\n";
      return true;
    }
    case SettingId::LogRetentionDays: {
      output << "log_retention_days=" << static_cast<unsigned int>(config.logRetentionDays) << "\n";
      return true;
    }
    case SettingId::LogDeduplicate: {
      output << "log_deduplicate=" << (config.logDeduplicate ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::PauseLiveLogs: {
      output << "pause_live_logs=" << (config.pauseLiveLogs ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::CrtEnabled: {
      output << "crt_enabled=" << (config.crtEnabled ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::CrtCurvatureStrength: {
      output << "crt_curvature_strength=" << config.crtCurvatureStrength << "\n";
      return true;
    }
    case SettingId::CrtScanlineIntensity: {
      output << "crt_scanline_intensity=" << config.crtScanlineIntensity << "\n";
      return true;
    }
    case SettingId::CrtScanlineSpacing: {
      output << "crt_scanline_spacing=" << static_cast<int>(config.crtScanlineSpacing) << "\n";
      return true;
    }
    case SettingId::CrtChromaticAberration: {
      output << "crt_chromatic_aberration=" << config.crtChromaticAberration << "\n";
      return true;
    }
    case SettingId::CrtPhosphorGlow: {
      output << "crt_phosphor_glow=" << config.crtPhosphorGlow << "\n";
      return true;
    }
    case SettingId::CrtFlickerAmount: {
      output << "crt_flicker_amount=" << config.crtFlickerAmount << "\n";
      return true;
    }
    case SettingId::CrtNoiseAmount: {
      output << "crt_noise_amount=" << config.crtNoiseAmount << "\n";
      return true;
    }
    case SettingId::CrtVignetteStrength: {
      output << "crt_vignette_strength=" << config.crtVignetteStrength << "\n";
      return true;
    }
    case SettingId::CrtSharpness: {
      output << "crt_sharpness=" << config.crtSharpness << "\n";
      return true;
    }
    case SettingId::CrtGhostOffset: {
      output << "crt_ghost_offset=" << static_cast<int>(config.crtGhostOffset) << "\n";
      return true;
    }
    case SettingId::IntroStepPx: {
      output << "intro_step_px=" << static_cast<int>(config.introStepPx) << "\n";
      return true;
    }
    case SettingId::IntroHoldMs: {
      output << "intro_hold_ms=" << static_cast<unsigned int>(config.introHoldMs) << "\n";
      return true;
    }
    case SettingId::IntroCreditDelayMs: {
      output << "intro_credit_delay_ms=" << static_cast<unsigned int>(config.introCreditDelayMs) << "\n";
      return true;
    }
    case SettingId::BorderEnabled: {
      output << "border_enabled=" << (config.borderEnabled ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::BorderChromaKeyR: {
      output << "border_key_r=" << config.borderChromaKeyR << "\n";
      return true;
    }
    case SettingId::BorderChromaKeyG: {
      output << "border_key_g=" << config.borderChromaKeyG << "\n";
      return true;
    }
    case SettingId::BorderChromaKeyB: {
      output << "border_key_b=" << config.borderChromaKeyB << "\n";
      return true;
    }
    case SettingId::BorderChromaKeyTolerance: {
      output << "border_key_tolerance=" << config.borderChromaKeyTolerance << "\n";
      return true;
    }
    case SettingId::CrtRgbShift: {
      output << "crt_rgb_shift=" << config.crtRgbShift << "\n";
      return true;
    }
    case SettingId::CrtGrain: {
      output << "crt_grain=" << config.crtGrain << "\n";
      return true;
    }
    case SettingId::CrtJitter: {
      output << "crt_jitter=" << config.crtJitter << "\n";
      return true;
    }
    case SettingId::CrtSubpixelMode: {
      output << "crt_subpixel_mode=" << config.crtSubpixelMode << "\n";
      return true;
    }
    case SettingId::CrtBloom: {
      output << "crt_bloom=" << config.crtBloom << "\n";
      return true;
    }
    case SettingId::CrtBurnInEnabled: {
      output << "crt_burn_in_enabled=" << (config.crtBurnInEnabled ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::CrtBurnInIntensity: {
      output << "crt_burn_in_intensity=" << config.crtBurnInIntensity << "\n";
      return true;
    }
    case SettingId::CrtBurnInDecayRate: {
      output << "crt_burn_in_decay_rate=" << config.crtBurnInDecayRate << "\n";
      return true;
    }
    case SettingId::AccentColorPreset: {
      output << "accent_color_preset=" << static_cast<int>(config.accentColorPreset) << "\n";
      return true;
    }
    case SettingId::FontFaceIndex: {
      output << "font_face_index=" << config.fontFaceIndex << "\n";
      return true;
    }
    case SettingId::DefaultTab: {
      output << "default_tab=" << static_cast<int>(config.defaultTab) << "\n";
      return true;
    }
    case SettingId::MinimizeToTray: {
      output << "minimize_to_tray=" << (config.minimizeToTray ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::StartMaximized: {
      output << "start_maximized=" << (config.startMaximized ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::SaveWindowPosition: {
      output << "save_window_position=" << (config.saveWindowPosition ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::HotkeyToggleCrt: {
      output << "hotkey_toggle_crt=" << static_cast<int>(config.hotkeyToggleCrt) << "\n";
      return true;
    }
    case SettingId::HotkeyReloadConfig: {
      output << "hotkey_reload_config=" << static_cast<int>(config.hotkeyReloadConfig) << "\n";
      return true;
    }
    case SettingId::CrtBrightness: {
      output << "crt_brightness=" << config.crtBrightness << "\n";
      return true;
    }
    case SettingId::CrtContrast: {
      output << "crt_contrast=" << config.crtContrast << "\n";
      return true;
    }
    case SettingId::CrtSaturation: {
      output << "crt_saturation=" << config.crtSaturation << "\n";
      return true;
    }
    case SettingId::CrtGamma: {
      output << "crt_gamma=" << config.crtGamma << "\n";
      return true;
    }
    case SettingId::CrtScanlineMode: {
      output << "crt_scanline_mode=" << static_cast<int>(config.crtScanlineMode) << "\n";
      return true;
    }
    case SettingId::CrtInterlace: {
      output << "crt_interlace=" << (config.crtInterlace ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::BorderImagePreset: {
      output << "border_image_preset=" << static_cast<int>(config.borderImagePreset) << "\n";
      return true;
    }
    case SettingId::Language: {
      output << "language=" << static_cast<int>(config.language) << "\n";
      return true;
    }
    case SettingId::ShowFps: {
      output << "show_fps=" << (config.showFps ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::WindowOpacity: {
      output << "window_opacity=" << config.windowOpacity << "\n";
      return true;
    }
    case SettingId::AlwaysOnTop: {
      output << "always_on_top=" << (config.alwaysOnTop ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::StartWithWindows: {
      output << "start_with_windows=" << (config.startWithWindows ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::ThemeMode: {
      output << "theme_mode=" << static_cast<int>(config.themeMode) << "\n";
      return true;
    }
    case SettingId::FrameTargetFps: {
      output << "frame_target_fps=" << config.frameTargetFps << "\n";
      return true;
    }
    case SettingId::VSyncEnabled: {
      output << "vsync_enabled=" << (config.vSyncEnabled ? "true" : "false") << "\n";
      return true;
    }
    case SettingId::ProcessPriority: {
      output << "process_priority=" << static_cast<int>(config.processPriority) << "\n";
      return true;
    }
    case SettingId::RelayEnabled: {
      output << "relay_enabled=" << (config.relayEnabled ? "true" : "false") << "\n";
      return true;
    }
    default: break;
  }
  return false;
}

}  // namespace monix
