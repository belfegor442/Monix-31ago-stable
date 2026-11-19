#include <doctest/doctest.h>

#include "themes/CoreMonitor/CoreMonitorTheme.hpp"
#include "telemetry/collectors/events/WindowsEventLogCollector.hpp"
#include "telemetry/collectors/network/NetworkCollectors.hpp"

namespace {
const RECT kReferenceClient { 0, 0, 1536, 1024 };
const RECT kHighDpiClient { 0, 0, 2560, 1440 };
const RECT kMatrixClient { 0, 0, 1536, 864 };
}

TEST_CASE("CoreMonitor 4x2 matrix dashboard hit tests map every panel to its page") {
  using monix::ui::CoreMonitorTheme;
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(kMatrixClient, POINT{ 180, 240 }) == 0);
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(kMatrixClient, POINT{ 550, 240 }) == 1);
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(kMatrixClient, POINT{ 920, 240 }) == 2);
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(kMatrixClient, POINT{ 1300, 240 }) == 3);
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(kMatrixClient, POINT{ 180, 650 }) == 4);
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(kMatrixClient, POINT{ 550, 650 }) == 5);
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(kMatrixClient, POINT{ 920, 650 }) == 6);
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(kMatrixClient, POINT{ 1300, 650 }) == 7);
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(kMatrixClient, POINT{ 384, 240 }) == -1);
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(kMatrixClient, POINT{ 800, 468 }) == -1);
  CHECK(CoreMonitorTheme::HitTestMatrixBackInput(kMatrixClient, POINT{ 120, 22 }));
  CHECK_FALSE(CoreMonitorTheme::HitTestMatrixBackInput(kMatrixClient, POINT{ 500, 22 }));

  int control = -1;
  CHECK(CoreMonitorTheme::HitTestMatrixWindowControlInput(kMatrixClient, POINT{ 1450, 25 }, control));
  CHECK(control == 0);
  CHECK(CoreMonitorTheme::HitTestMatrixWindowControlInput(kMatrixClient, POINT{ 1480, 25 }, control));
  CHECK(control == 1);
  CHECK(CoreMonitorTheme::HitTestMatrixWindowControlInput(kMatrixClient, POINT{ 1510, 25 }, control));
  CHECK(control == 2);
  CHECK_FALSE(CoreMonitorTheme::HitTestMatrixWindowControlInput(kMatrixClient, POINT{ 1410, 25 }, control));

  CHECK(CoreMonitorTheme::HitTestMatrixLogActionInput(kMatrixClient, POINT{ 40, 516 }) == 0);
  CHECK(CoreMonitorTheme::HitTestMatrixLogActionInput(kMatrixClient, POINT{ 120, 516 }) == 1);
  CHECK(CoreMonitorTheme::HitTestMatrixLogActionInput(kMatrixClient, POINT{ 180, 516 }) == 2);
  CHECK(CoreMonitorTheme::HitTestMatrixPauseToggleInput(kMatrixClient, POINT{ 180, 516 }));
  CHECK(CoreMonitorTheme::HitTestMatrixLogActionInput(kMatrixClient, POINT{ 250, 516 }) == 3);
  CHECK(CoreMonitorTheme::HitTestMatrixLogActionInput(kMatrixClient, POINT{ 320, 516 }) == 4);
  CHECK(CoreMonitorTheme::HitTestMatrixLogActionInput(kMatrixClient, POINT{ 86, 516 }) == -1);
  CHECK_FALSE(CoreMonitorTheme::HitTestMatrixPauseToggleInput(kMatrixClient, POINT{ 250, 516 }));
  CHECK(CoreMonitorTheme::HitTestMatrixLogActionInput(kMatrixClient, POINT{ 200, 548 }) == -1);

  CHECK(CoreMonitorTheme::HitTestMatrixSettingToggleInput(kMatrixClient, POINT{ 1200, 550 }) == 0);
  CHECK(CoreMonitorTheme::HitTestMatrixSettingToggleInput(kMatrixClient, POINT{ 1200, 582 }) == 1);
  CHECK(CoreMonitorTheme::HitTestMatrixSettingToggleInput(kMatrixClient, POINT{ 1200, 614 }) == 2);
  CHECK(CoreMonitorTheme::HitTestMatrixSettingToggleInput(kMatrixClient, POINT{ 1200, 646 }) == 3);
  CHECK(CoreMonitorTheme::HitTestMatrixSettingToggleInput(kMatrixClient, POINT{ 1200, 678 }) == 4);
  CHECK(CoreMonitorTheme::HitTestMatrixSettingToggleInput(kMatrixClient, POINT{ 1200, 710 }) == 5);
  CHECK(CoreMonitorTheme::HitTestMatrixSettingToggleInput(kMatrixClient, POINT{ 900, 550 }) == -1);
  CHECK(CoreMonitorTheme::HitTestMatrixSettingToggleInput(kMatrixClient, POINT{ 1200, 740 }) == -1);
}

TEST_CASE("CoreMonitor matrix dashboard hit tests scale to high DPI without changing panel targets") {
  using monix::ui::CoreMonitorTheme;
  const RECT wideClient { 0, 0, 2560, 1440 };
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(wideClient, POINT{ 300, 400 }) == 0);
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(wideClient, POINT{ 930, 400 }) == 1);
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(wideClient, POINT{ 1530, 400 }) == 2);
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(wideClient, POINT{ 2200, 400 }) == 3);
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(wideClient, POINT{ 300, 1080 }) == 4);
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(wideClient, POINT{ 930, 1080 }) == 5);
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(wideClient, POINT{ 1530, 1080 }) == 6);
  CHECK(CoreMonitorTheme::HitTestMatrixTileInput(wideClient, POINT{ 2200, 1080 }) == 7);
}

TEST_CASE("CoreMonitor reference sidebar hit tests match its eight requested pages") {
  int selected = -1;
  CHECK(monix::ui::CoreMonitorTheme::HitTestMenu(kReferenceClient, POINT{ 80, 148 }, selected, 3));
  CHECK(selected == 0);
  CHECK(monix::ui::CoreMonitorTheme::HitTestMenu(kReferenceClient, POINT{ 240, 330 }, selected, 3));
  CHECK(selected == 7);
  CHECK_FALSE(monix::ui::CoreMonitorTheme::HitTestMenu(kReferenceClient, POINT{ 265, 148 }, selected, 3));
}

TEST_CASE("Modern sidebar hit tests use its taller rows") {
  int selected = -1;
  CHECK(monix::ui::CoreMonitorTheme::HitTestMenu(kReferenceClient, POINT{ 55, 130 }, selected, 5));
  CHECK(selected == 0);
  CHECK(monix::ui::CoreMonitorTheme::HitTestMenu(kReferenceClient, POINT{ 55, 500 }, selected, 5));
  CHECK(selected == 7);
}

TEST_CASE("Reference dashboard panels route to the eight requested sections") {
  int section = -1;
  CHECK(monix::ui::CoreMonitorTheme::HitTestDashboardAction(kReferenceClient, POINT{ 380, 190 }, section));
  CHECK(section == 1); // Hardware
  CHECK(monix::ui::CoreMonitorTheme::HitTestDashboardAction(kReferenceClient, POINT{ 930, 190 }, section));
  CHECK(section == 6); // Network
  CHECK(monix::ui::CoreMonitorTheme::HitTestDashboardAction(kReferenceClient, POINT{ 400, 620 }, section));
  CHECK(section == 2); // Processes
  CHECK(monix::ui::CoreMonitorTheme::HitTestDashboardAction(kReferenceClient, POINT{ 1390, 170 }, section));
  CHECK(section == 4); // Monix event stream is LOG, not Windows Events
  CHECK(monix::ui::CoreMonitorTheme::HitTestDashboardAction(kReferenceClient, POINT{ 1390, 500 }, section));
  CHECK(section == 1); // Hardware / health
  CHECK(monix::ui::CoreMonitorTheme::HitTestDashboardAction(kReferenceClient, POINT{ 1390, 670 }, section));
  CHECK(section == 1); // Hardware / system diagnostics
  CHECK(monix::ui::CoreMonitorTheme::HitTestDashboardAction(kReferenceClient, POINT{ 700, 850 }, section));
  CHECK(section == 4); // LOG
  CHECK(monix::ui::CoreMonitorTheme::HitTestDashboardAction(kReferenceClient, POINT{ 900, 610 }, section));
  CHECK(section == 3); // GPU frame-time panel opens Performance
  CHECK_FALSE(monix::ui::CoreMonitorTheme::HitTestDashboardAction(kReferenceClient, POINT{ 800, 50 }, section));
}

TEST_CASE("Reference dashboard hover focus ids are independent from page navigation ids") {
  using monix::ui::CoreMonitorTheme;
  CHECK(CoreMonitorTheme::DashboardPageForFocus(1) == 4);
  CHECK(CoreMonitorTheme::DashboardPageForFocus(2) == 2);
  CHECK(CoreMonitorTheme::DashboardPageForFocus(3) == 1);
  CHECK(CoreMonitorTheme::DashboardPageForFocus(4) == 4);
  CHECK(CoreMonitorTheme::DashboardPageForFocus(7) == 6);
  CHECK(CoreMonitorTheme::DashboardPageForFocus(5) == -1);

  int focus = -1;
  CHECK(monix::ui::CoreMonitorTheme::HitTestDashboardFocus(
    kReferenceClient, POINT{ 400, 620 }, focus));
  CHECK(focus == 2); // Process table
  CHECK(monix::ui::CoreMonitorTheme::HitTestDashboardFocus(
    kReferenceClient, POINT{ 930, 190 }, focus));
  CHECK(focus == 7); // Network card's visual focus id
  CHECK(monix::ui::CoreMonitorTheme::HitTestDashboardFocus(
    kReferenceClient, POINT{ 1390, 170 }, focus));
  CHECK(focus == 4); // Event stream
  CHECK(monix::ui::CoreMonitorTheme::HitTestDashboardFocus(
    kReferenceClient, POINT{ 1390, 670 }, focus));
  CHECK(focus == 3); // Disk panel
  CHECK(monix::ui::CoreMonitorTheme::HitTestDashboardFocus(
    kReferenceClient, POINT{ 700, 850 }, focus));
  CHECK(focus == 1); // Log panel
  CHECK_FALSE(monix::ui::CoreMonitorTheme::HitTestDashboardFocus(
    kReferenceClient, POINT{ 800, 50 }, focus));
}

TEST_CASE("Theme catalog exposes stable ids and the green and amber CRT themes") {
  using namespace monix::ui;
  CHECK(CoreMonitorTheme::kMenuCount == 8);
  CHECK(kCoreMonitorThemeMode == 3);
  CHECK(kAmberCrtThemeMode == 6);
  CHECK(kThemeModeMax == kAmberCrtThemeMode);
  const ThemeDescriptor* green = FindTheme(kCoreMonitorThemeMode);
  const ThemeDescriptor* amber = FindTheme(kAmberCrtThemeMode);
  REQUIRE(green != nullptr);
  REQUIRE(amber != nullptr);
  CHECK(std::wstring(green->id) == L"green-phosphor");
  CHECK(std::wstring(green->displayName) == L"MONIX / GREEN PHOSPHOR");
  CHECK(green->crt);
  CHECK(amber->crt);
  CHECK(std::wstring(amber->id) == L"amber-phosphor");
  CHECK(std::wstring(amber->displayName) == L"MONIX / AMBER PHOSPHOR");
  CHECK(IsReferenceDashboardTheme(kCoreMonitorThemeMode));
  CHECK(IsReferenceDashboardTheme(kAmberCrtThemeMode));
  CHECK_FALSE(IsReferenceDashboardTheme(kWin98ThemeMode));
  CHECK(ThemeCatalog().size() == 7);
}

TEST_CASE("Reference header controls and log filter have distinct hit regions") {
  int control = -1;
  CHECK(monix::ui::CoreMonitorTheme::HitTestWindowControl(kReferenceClient, POINT{ 1412, 50 }, control));
  CHECK(control == 0);
  CHECK(monix::ui::CoreMonitorTheme::HitTestWindowControl(kReferenceClient, POINT{ 1444, 50 }, control));
  CHECK(control == 1);
  CHECK(monix::ui::CoreMonitorTheme::HitTestWindowControl(kReferenceClient, POINT{ 1476, 50 }, control));
  CHECK(control == 2);
  CHECK(monix::ui::CoreMonitorTheme::HitTestWindowDrag(kReferenceClient, POINT{ 700, 50 }));
  CHECK_FALSE(monix::ui::CoreMonitorTheme::HitTestWindowDrag(kReferenceClient, POINT{ 1444, 50 }));
  CHECK(monix::ui::CoreMonitorTheme::HitTestLogFilter(kReferenceClient, POINT{ 400, 778 }));
  CHECK_FALSE(monix::ui::CoreMonitorTheme::HitTestLogFilter(kReferenceClient, POINT{ 800, 778 }));
}

TEST_CASE("CoreMonitor hit tests use physical high-DPI full-window coordinates") {
  int selected = -1;
  CHECK(monix::ui::CoreMonitorTheme::HitTestMenu(
    kHighDpiClient, POINT{ 426, 209 }, selected, 3));
  CHECK(selected == 0);

  int section = -1;
  CHECK(monix::ui::CoreMonitorTheme::HitTestDashboardAction(
    kHighDpiClient, POINT{ 2155, 239 }, section));
  CHECK(section == 4);

  int control = -1;
  CHECK(monix::ui::CoreMonitorTheme::HitTestWindowControl(
    kHighDpiClient, POINT{ 2350, 70 }, control));
  CHECK(control == 0);
}

TEST_CASE("Settings page controls target the configured setting identifiers") {
  using monix::SettingId;
  using monix::ui::CoreMonitorTheme;

  SettingId selected = SettingId::TelemetryIntervalMs;
  int direction = 0;
  CHECK(CoreMonitorTheme::HitTestSettingsAction(
    kReferenceClient, POINT{ 400, 200 }, selected, direction));
  CHECK(selected == SettingId::ThemeMode);
  CHECK(direction == -1);

  CHECK(CoreMonitorTheme::HitTestSettingsAction(
    kReferenceClient, POINT{ 400, 280 }, selected, direction));
  CHECK(selected == SettingId::CrtEnabled);

  CHECK(CoreMonitorTheme::HitTestSettingsAction(
    kReferenceClient, POINT{ 800, 200 }, selected, direction));
  CHECK(selected == SettingId::TelemetryIntervalMs);
  CHECK(direction == -1);

  CHECK(CoreMonitorTheme::HitTestSettingsAction(
    kReferenceClient, POINT{ 900, 600 }, selected, direction));
  CHECK(selected == SettingId::AlwaysOnTop);
  CHECK_FALSE(CoreMonitorTheme::HitTestSettingsAction(
    kReferenceClient, POINT{ 270, 200 }, selected, direction));
}

TEST_CASE("Windows Event Log filters and row selection map to real event records") {
  using monix::LogEntry;
  using monix::ui::CoreMonitorTheme;
  using monix::ui::CoreMonitorThemeContext;

  int filterControl = -1;
  CHECK(CoreMonitorTheme::HitTestWindowsEventFilters(
    kReferenceClient, POINT{ 520, 150 }, filterControl));
  CHECK(filterControl == 0);
  CHECK(CoreMonitorTheme::HitTestWindowsEventFilters(
    kReferenceClient, POINT{ 680, 150 }, filterControl));
  CHECK(filterControl == 1);
  CHECK_FALSE(CoreMonitorTheme::HitTestWindowsEventFilters(
    kReferenceClient, POINT{ 760, 150 }, filterControl));

  std::vector<LogEntry> entries(3);
  entries[0].eventId = 11;
  entries[0].module = L"windows-event-log";
  entries[0].severity = L"INFO";
  entries[0].metadata = L"channel=System;provider=Kernel;event_id=1;record_id=101;event_time=2026-11-18 10:00:00";

  entries[1].eventId = 22;
  entries[1].module = L"windows-event-log";
  entries[1].severity = L"WARNING";
  entries[1].metadata = L"channel=Application;provider=Application Error;event_id=1000;record_id=202;event_time=2026-11-18 10:01:00";

  entries[2].eventId = 33;
  entries[2].module = L"windows-event-log";
  entries[2].severity = L"ERROR";
  entries[2].metadata = L"channel=Security;provider=Microsoft-Windows-Security-Auditing;event_id=4625;record_id=303;event_time=2026-11-18 10:02:00";

  CoreMonitorThemeContext context;
  context.logs = &entries;
  CHECK(CoreMonitorTheme::WindowsEventCountForContext(context) == 3u);
  context.windowsEventChannelFilter = 3;
  CHECK(CoreMonitorTheme::WindowsEventCountForContext(context) == 1u);
  context.windowsEventSeverityFilter = 3;
  CHECK(CoreMonitorTheme::WindowsEventCountForContext(context) == 1u);
  CHECK(CoreMonitorTheme::HitTestWindowsEventRow(
    kReferenceClient, POINT{ 420, 210 }, context) == 33u);

  context.windowsEventSeverityFilter = 4;
  CHECK(CoreMonitorTheme::WindowsEventCountForContext(context) == 0u);
  CHECK(CoreMonitorTheme::HitTestWindowsEventRow(
    kReferenceClient, POINT{ 420, 210 }, context) == 0u);
}

TEST_CASE("Windows Event Log severity levels map to Monix severities") {
  using monix::EventSeverity;
  using monix::WindowsEventLogCollector;

  CHECK(WindowsEventLogCollector::SeverityFromLevel(1) == EventSeverity::Critical);
  CHECK(WindowsEventLogCollector::SeverityFromLevel(2) == EventSeverity::High);
  CHECK(WindowsEventLogCollector::SeverityFromLevel(3) == EventSeverity::Medium);
  CHECK(WindowsEventLogCollector::SeverityFromLevel(4) == EventSeverity::Info);
  CHECK(WindowsEventLogCollector::SeverityFromLevel(5) == EventSeverity::Low);
  CHECK(WindowsEventLogCollector::SeverityFromLevel(0) == EventSeverity::Info);
  CHECK(WindowsEventLogCollector::SeverityFromLevel(255) == EventSeverity::Info);
}

TEST_CASE("Windows Event Log access diagnostics explain elevated Security requirements") {
  using monix::WindowsEventLogCollector;

  const std::wstring denied =
    WindowsEventLogCollector::DescribeQueryFailure(L"Security", ERROR_ACCESS_DENIED);
  CHECK(denied.find(L"Security") != std::wstring::npos);
  CHECK(denied.find(L"elevated session") != std::wstring::npos);

  const std::wstring unavailable =
    WindowsEventLogCollector::DescribeQueryFailure(L"Application", ERROR_INVALID_NAME);
  CHECK(unavailable.find(L"Application") != std::wstring::npos);
  CHECK(unavailable.find(std::to_wstring(ERROR_INVALID_NAME)) != std::wstring::npos);
}

TEST_CASE("Network primary link capacity ignores virtual adapters without a default gateway") {
  using monix::NetworkLinkCandidate;
  using monix::SelectPrimaryLinkSpeed;

  const std::vector<NetworkLinkCandidate> adapters {
    { 100000000000ull, 5u, false },   // Tailscale: active, but not the default route.
    { 1000000000ull, 25u, true },     // Ethernet: physical internet route.
    { 1000000000ull, 50u, false },    // VirtualBox host-only network.
    { 10000000000ull, 10u, false }    // Disconnected VPN.
  };
  CHECK(SelectPrimaryLinkSpeed(adapters) == 1000000000ull);
}

TEST_CASE("Network primary link capacity uses interface metric and refuses unknown routes") {
  using monix::NetworkLinkCandidate;
  using monix::SelectPrimaryLinkSpeed;

  const std::vector<NetworkLinkCandidate> candidates {
    { 1000000000ull, 30u, true },
    { 2500000000ull, 15u, true },
    { 100000000000ull, 1u, false }
  };
  CHECK(SelectPrimaryLinkSpeed(candidates) == 2500000000ull);
  CHECK(SelectPrimaryLinkSpeed({}) == 0ull);
}
