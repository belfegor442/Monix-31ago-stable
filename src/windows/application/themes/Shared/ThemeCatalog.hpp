#pragma once

#include <array>

namespace monix::ui {

inline constexpr int kDarkThemeMode = 0;
inline constexpr int kLightThemeMode = 1;
inline constexpr int kSystemThemeMode = 2;
inline constexpr int kCoreMonitorThemeMode = 3;
inline constexpr int kWin98ThemeMode = 4;
inline constexpr int kModernThemeMode = 5;
inline constexpr int kAmberCrtThemeMode = 6;
inline constexpr int kThemeModeMax = kAmberCrtThemeMode;

struct ThemeDescriptor {
  int mode;
  const wchar_t* id;
  const wchar_t* displayName;
  const wchar_t* description;
  bool crt;
  bool frameless;
};

const std::array<ThemeDescriptor, 7>& ThemeCatalog();
const ThemeDescriptor* FindTheme(int mode) noexcept;
const wchar_t* const* ThemeModeNames() noexcept;
bool IsCrtTheme(int mode) noexcept;
bool IsReferenceDashboardTheme(int mode) noexcept;

} // namespace monix::ui
