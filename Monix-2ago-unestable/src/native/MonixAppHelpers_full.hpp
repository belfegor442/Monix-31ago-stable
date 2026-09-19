#pragma once

#include <algorithm>
#include <array>
#include <filesystem>
#include <string>
#include <vector>
#include "settings/SettingsRegistry.hpp"
#include <array>
#include <string>

const std::array<monix::SettingId, 10>& RuntimeSettings();
const std::array<monix::SettingId, 10>& LoggingSettings();
const std::array<monix::SettingId, 11>& FullCrtSettings();
const std::array<monix::SettingId, 5>& AdvancedCrtSettings();
const std::array<monix::SettingId, 3>& BurnInSettings();
const std::array<monix::SettingId, 6>& BorderSettings();
const std::array<monix::SettingId, 3>& IntroAnimSettings();
const std::array<monix::SettingId, 2>& ThemeSettings();
const std::array<monix::SettingId, 4>& WindowStartupSettings();
const std::array<monix::SettingId, 2>& HotkeySettings();
const std::array<monix::SettingId, 4>& ColorCorrectionSettings();
const std::array<monix::SettingId, 2>& ScanlineStyleSettings();
const std::array<monix::SettingId, 3>& GeneralExtendedSettings();
const std::array<monix::SettingId, 3>& SystemExtendedSettings();
const std::array<monix::SettingId, 3>& PerformanceSettings();
const std::array<monix::SettingId, 71>& EditableSettings();

std::array<std::wstring, 8> IntroLogo();
