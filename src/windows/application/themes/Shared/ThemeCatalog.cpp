#include "ThemeCatalog.hpp"

namespace monix::ui {

const std::array<ThemeDescriptor, 7>& ThemeCatalog() {
  static constexpr std::array<ThemeDescriptor, 7> themes {{
    { kDarkThemeMode, L"legacy-dark", L"DARK (LEGACY)", L"Classic Monix dark interface", false, false },
    { kLightThemeMode, L"legacy-light", L"LIGHT (LEGACY)", L"Classic Monix light interface", false, false },
    { kSystemThemeMode, L"legacy-system", L"SYSTEM (LEGACY)", L"Classic Monix system appearance", false, false },
    { kCoreMonitorThemeMode, L"green-phosphor", L"MONIX / GREEN PHOSPHOR", L"1980s green phosphor CRT instrument console", true, true },
    { kWin98ThemeMode, L"windows-98", L"WINDOWS 98", L"Windows 98 native desktop interface", false, true },
    { kModernThemeMode, L"modern-blue", L"MODERN", L"Modern blue interface", false, false },
    { kAmberCrtThemeMode, L"amber-phosphor", L"MONIX / AMBER PHOSPHOR", L"1980s amber phosphor CRT instrument console", true, true }
  }};
  return themes;
}

const ThemeDescriptor* FindTheme(int mode) noexcept {
  const auto& themes = ThemeCatalog();
  for (const auto& theme : themes) {
    if (theme.mode == mode) return &theme;
  }
  return nullptr;
}

const wchar_t* const* ThemeModeNames() noexcept {
  static constexpr const wchar_t* names[] = {
    L"DARK (LEGACY)",
    L"LIGHT (LEGACY)",
    L"SYSTEM (LEGACY)",
    L"MONIX / GREEN PHOSPHOR",
    L"WINDOWS 98",
    L"MODERN",
    L"MONIX / AMBER PHOSPHOR"
  };
  return names;
}

bool IsCrtTheme(int mode) noexcept {
  const auto* theme = FindTheme(mode);
  return theme && theme->crt;
}

bool IsReferenceDashboardTheme(int mode) noexcept {
  return mode == kCoreMonitorThemeMode || mode == kAmberCrtThemeMode;
}

} // namespace monix::ui
