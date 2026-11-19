#pragma once
  static void DrawSettingsTab(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    const Snapshot& s = SnapshotOrDefault(ctx);
    const Config& cfg = ctx.config;
    const int contentY = 96;
    const int contentH = 894;

    DrawGroupbox(dc, c, 8, contentY, 1520, contentH, L"CONTROL PANEL", c.fonts->titleBar);

    const int catX = 16;
    const int catY = contentY + 18;
    const int catW = 180;
    const int catH = contentH - 36;

    RECT catBg = R(c, catX, catY, catW, catH);
    Fill(dc, catBg, kWin98White);
    Win98Bevel(dc, catBg, true);

    struct Category { const wchar_t* icon; const wchar_t* label; };
    static const std::array<Category, 6> categories {{
      { L"\u2699", L"System" },
      { L"\u25A0", L"Display" },
      { L"\u2261", L"Telemetry" },
      { L"\u2263", L"Logging" },
      { L"\u26A0", L"Security" },
      { L"\u2139", L"About" }
    }};

    const int selectedCat = ctx.settingsCategory;
    int catItemY = catY + 4;
    for (int i = 0; i < static_cast<int>(categories.size()); ++i) {
      bool selected = (i == selectedCat);
      RECT itemBg = { X(c, catX + 2), Y(c, catItemY), X(c, catX + catW - 2), Y(c, catItemY + 22) };
      if (selected) {
        Fill(dc, itemBg, kWin98Highlight);
        Line(dc, itemBg.left, itemBg.top, itemBg.right - 1, itemBg.top, kWin98ButtonDkShadow);
        Line(dc, itemBg.left, itemBg.top, itemBg.left, itemBg.bottom - 1, kWin98ButtonDkShadow);
        Line(dc, itemBg.right - 1, itemBg.top, itemBg.right - 1, itemBg.bottom - 1, kWin98ButtonHighlight);
        Line(dc, itemBg.left, itemBg.bottom - 1, itemBg.right - 1, itemBg.bottom - 1, kWin98ButtonHighlight);
      } else {
        Fill(dc, itemBg, (i % 2 == 0) ? kWin98White : RGB(240, 240, 240));
        Line(dc, itemBg.left, itemBg.top, itemBg.right - 1, itemBg.top, RGB(210, 210, 210));
        Line(dc, itemBg.left, itemBg.bottom - 1, itemBg.right - 1, itemBg.bottom - 1, RGB(210, 210, 210));
      }

      RECT iconRect = { X(c, catX + 8), Y(c, catItemY + 3), X(c, catX + 22), Y(c, catItemY + 19) };
      const Gdiplus::Bitmap* catFrame = selected ? c.assets->innerFrame : c.assets->innerFrameInverted;
      if (catFrame) {
        BlitAsset(dc, catFrame, iconRect);
      } else {
        Fill(dc, iconRect, selected ? kWin98Highlight : RGB(240, 240, 240));
      }
      Text(dc, R(c, catX + 8, catItemY + 2, 14, 18), categories[i].icon,
           c.fonts->menuFont, selected ? kWin98HighlightText : kWin98Black,
           DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, catX + 28, catItemY + 2, catW - 36, 18), categories[i].label,
           c.fonts->menuFont, selected ? kWin98HighlightText : kWin98Black,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      catItemY += 24;
    }

    const int panelX = catX + catW + 10;
    const int panelW = 1520 - catW - 18;
    const int panelH = catH;

    RECT panelBg = R(c, panelX, catY, panelW, panelH);
    Fill(dc, panelBg, kWin98Gray);

    auto DrawSettingRow = [&](int x, int y, int w, const std::wstring& label, const std::wstring& value, int /*settingIdx*/) {
      RECT labelBg = R(c, x, y, w / 2, 20);
      Text(dc, labelBg, label, c.fonts->menuFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

      RECT valBg = R(c, x + w / 2, y, w / 2 - 50, 20);
      Fill(dc, valBg, kWin98White);
      Win98Bevel(dc, valBg, true);
      Text(dc, R(c, x + w / 2 + 4, y + 1, w / 2 - 58, 18), value, c.fonts->menuFont, kWin98Black,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

      RECT btnMinus = R(c, x + w - 44, y, 18, 20);
      if (c.assets->buttonNormal) {
        BlitAsset(dc, c.assets->buttonNormal, btnMinus);
      } else {
        Fill(dc, btnMinus, kWin98ButtonFace);
        Win98Bevel(dc, btnMinus, false);
      }
      Text(dc, btnMinus, L"-", c.fonts->titleBar, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

      RECT btnPlus = R(c, x + w - 22, y, 18, 20);
      if (c.assets->buttonNormal) {
        BlitAsset(dc, c.assets->buttonNormal, btnPlus);
      } else {
        Fill(dc, btnPlus, kWin98ButtonFace);
        Win98Bevel(dc, btnPlus, false);
      }
      Text(dc, btnPlus, L"+", c.fonts->titleBar, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    };

    auto DrawToggleRow = [&](int x, int y, int w, const std::wstring& label, bool enabled) {
      RECT labelBg = R(c, x, y, w - 30, 20);
      Text(dc, labelBg, label, c.fonts->menuFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

      RECT checkBg = R(c, x + w - 28, y + 2, 16, 16);
      const Gdiplus::Bitmap* toggleImg = enabled ? c.assets->toggleSelected : c.assets->toggleInactive;
      if (toggleImg) {
        BlitAsset(dc, toggleImg, checkBg);
      } else {
        Fill(dc, checkBg, kWin98White);
        Win98Bevel(dc, checkBg, true);
        if (enabled) {
          HGDIOBJ oldF = SelectObject(dc, c.fonts->menuFont);
          SetBkMode(dc, TRANSPARENT);
          SetTextColor(dc, kWin98Black);
          DrawTextW(dc, L"\u2713", -1, &checkBg, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
          SelectObject(dc, oldF);
        }
      }
    };

    int sy = catY + 12;
    const int sx = panelX + 12;
    const int sw = panelW - 24;

    if (selectedCat == 0) {
      Text(dc, R(c, sx, sy, sw, 20), L"System Settings", c.fonts->titleBar, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      sy += 28;
      Divider(dc, c, sx, sy, sx + sw);
      sy += 8;

      DrawToggleRow(sx, sy, sw, L"Always on Top", cfg.alwaysOnTop); sy += 28;
      DrawToggleRow(sx, sy, sw, L"Minimize to Tray", cfg.minimizeToTray); sy += 28;
      DrawToggleRow(sx, sy, sw, L"Start with Windows", cfg.startWithWindows); sy += 28;
      DrawToggleRow(sx, sy, sw, L"Start Maximized", cfg.startMaximized); sy += 28;
      DrawToggleRow(sx, sy, sw, L"Save Window Position", cfg.saveWindowPosition); sy += 28;
      DrawToggleRow(sx, sy, sw, L"Show FPS", cfg.showFps); sy += 28;
      DrawToggleRow(sx, sy, sw, L"V-Sync", cfg.vSyncEnabled); sy += 28;

      const wchar_t* const* themeNames = ThemeModeNames();
      const int themeIdx = std::clamp(cfg.themeMode, 0, kThemeModeMax);
      DrawSettingRow(sx, sy, sw, L"Theme", themeNames[themeIdx], 0); sy += 28;

      std::wstring prioNames[] = { L"Normal", L"High", L"Realtime" };
      int prioIdx = std::clamp(cfg.processPriority, 0, 2);
      DrawSettingRow(sx, sy, sw, L"Process Priority", prioNames[prioIdx], 1); sy += 28;

      DrawSettingRow(sx, sy, sw, L"Font Scale", Fixed(cfg.fontScale, 2), 2); sy += 28;
      DrawSettingRow(sx, sy, sw, L"Window Opacity", Fixed(cfg.windowOpacity * 100.0, 0) + L"%", 3); sy += 28;

      RECT infoBg = R(c, sx, sy + 4, sw, 60);
      Fill(dc, infoBg, kWin98White);
      Win98Bevel(dc, infoBg, true);
      Text(dc, R(c, sx + 8, sy + 8, sw - 16, 14), L"Host: " + s.host, c.fonts->smallFont, kWin98Black,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, sx + 8, sy + 24, sw - 16, 14), L"Uptime: " + Hms(s.uptimeSeconds), c.fonts->smallFont, kWin98Black,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, sx + 8, sy + 40, sw - 16, 14), s.gpuModel.empty() ? std::wstring(L"GPU: N/A") : L"GPU: " + s.gpuModel + (s.gpuDriverVersion.empty() ? std::wstring() : L" (" + s.gpuDriverVersion + L")"), c.fonts->smallFont, kWin98Black,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);

    } else if (selectedCat == 1) {
      Text(dc, R(c, sx, sy, sw, 20), L"Display Settings", c.fonts->titleBar, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      sy += 28;
      Divider(dc, c, sx, sy, sx + sw);
      sy += 8;

      DrawToggleRow(sx, sy, sw, L"CRT Shader Effect", cfg.crtEnabled); sy += 28;
      DrawSettingRow(sx, sy, sw, L"CRT Brightness", Fixed(cfg.crtBrightness, 2), 10); sy += 28;
      DrawSettingRow(sx, sy, sw, L"CRT Contrast", Fixed(cfg.crtContrast, 2), 11); sy += 28;
      DrawSettingRow(sx, sy, sw, L"CRT Saturation", Fixed(cfg.crtSaturation, 2), 12); sy += 28;
      DrawSettingRow(sx, sy, sw, L"CRT Gamma", Fixed(cfg.crtGamma, 2), 13); sy += 28;
      DrawSettingRow(sx, sy, sw, L"Curvature", Fixed(cfg.crtCurvatureStrength, 3), 14); sy += 28;
      DrawSettingRow(sx, sy, sw, L"Scanline Intensity", Fixed(cfg.crtScanlineIntensity, 2), 15); sy += 28;
      DrawSettingRow(sx, sy, sw, L"Chromatic Aberr.", Fixed(cfg.crtChromaticAberration, 3), 16); sy += 28;
      DrawSettingRow(sx, sy, sw, L"Phosphor Glow", Fixed(cfg.crtPhosphorGlow, 2), 17); sy += 28;
      DrawSettingRow(sx, sy, sw, L"Vignette", Fixed(cfg.crtVignetteStrength, 2), 18); sy += 28;
      DrawSettingRow(sx, sy, sw, L"Sharpness", Fixed(cfg.crtSharpness, 2), 19); sy += 28;
      DrawSettingRow(sx, sy, sw, L"Flicker", Fixed(cfg.crtFlickerAmount, 3), 20); sy += 28;
      DrawSettingRow(sx, sy, sw, L"Noise", Fixed(cfg.crtNoiseAmount, 3), 21); sy += 28;

      DrawToggleRow(sx, sy, sw, L"Burn-In Effect", cfg.crtBurnInEnabled); sy += 28;
      DrawSettingRow(sx, sy, sw, L"Burn-In Intensity", Fixed(cfg.crtBurnInIntensity, 2), 22); sy += 28;
      DrawToggleRow(sx, sy, sw, L"Border Image", cfg.borderEnabled); sy += 28;

      RECT resInfo = R(c, sx, sy + 4, sw, 40);
      Fill(dc, resInfo, kWin98White);
      Win98Bevel(dc, resInfo, true);
      Text(dc, R(c, sx + 8, sy + 8, sw - 16, 14), L"Resolution: " + std::to_wstring(s.displayWidth) + L"x" + std::to_wstring(s.displayHeight),
           c.fonts->smallFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, sx + 8, sy + 24, sw - 16, 14), L"Refresh: " + std::to_wstring(s.displayRefreshRateHz) + L"Hz  |  Monitors: " + std::to_wstring(s.displayMonitorCount),
           c.fonts->smallFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    } else if (selectedCat == 2) {
      Text(dc, R(c, sx, sy, sw, 20), L"Telemetry Settings", c.fonts->titleBar, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      sy += 28;
      Divider(dc, c, sx, sy, sx + sw);
      sy += 8;

      DrawToggleRow(sx, sy, sw, L"Analytics History", cfg.analyticsHistoryEnabled); sy += 28;
      DrawSettingRow(sx, sy, sw, L"History Capacity", std::to_wstring(cfg.historyCapacity), 30); sy += 28;
      DrawSettingRow(sx, sy, sw, L"Telemetry Interval", std::to_wstring(cfg.telemetryIntervalMs) + L"ms", 31); sy += 28;
      DrawSettingRow(sx, sy, sw, L"Frame Interval", std::to_wstring(cfg.frameIntervalMs) + L"ms", 32); sy += 28;
      DrawSettingRow(sx, sy, sw, L"Target FPS", std::to_wstring(cfg.frameTargetFps) + L" (0=auto)", 33); sy += 28;

      RECT infoBg = R(c, sx, sy + 4, sw, 100);
      Fill(dc, infoBg, kWin98White);
      Win98Bevel(dc, infoBg, true);
      Text(dc, R(c, sx + 8, sy + 8, sw - 16, 14), L"Snapshot Data:", c.fonts->smallFont, kWin98DarkGray,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, sx + 8, sy + 24, sw - 16, 14), L"CPU: " + Fixed(s.cpuPct, 1) + L"%  |  RAM: " + Fixed(BytesToGb(s.ramUsedBytes), 1) + L"/" + Fixed(BytesToGb(s.ramTotalBytes), 1) + L"GB",
           c.fonts->smallFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, sx + 8, sy + 40, sw - 16, 14), L"GPU: " + Fixed(s.gpuPct, 1) + L"%  |  Temp: " + (s.gpuTempC > 0.0 ? Fixed(s.gpuTempC, 0) + L"\u00B0C" : std::wstring(L"--")),
           c.fonts->smallFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, sx + 8, sy + 56, sw - 16, 14), L"Net: " + RateText(s.netDownBytesPerSec) + L" / " + RateText(s.netUpBytesPerSec),
           c.fonts->smallFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, sx + 8, sy + 72, sw - 16, 14), L"Processes: " + std::to_wstring(s.processCount) + L"  |  Threads: " + std::to_wstring(s.threadCount),
           c.fonts->smallFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    } else if (selectedCat == 3) {
      Text(dc, R(c, sx, sy, sw, 20), L"Logging Settings", c.fonts->titleBar, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      sy += 28;
      Divider(dc, c, sx, sy, sx + sw);
      sy += 8;

      std::wstring logLevels[] = { L"Debug", L"Info", L"Warn", L"Error", L"Critical" };
      int logIdx = std::clamp(static_cast<int>(cfg.logLevel), 0, 4);
      DrawSettingRow(sx, sy, sw, L"Log Level", logLevels[logIdx], 40); sy += 28;

      DrawToggleRow(sx, sy, sw, L"Log Milliseconds", cfg.logMilliseconds); sy += 28;
      DrawToggleRow(sx, sy, sw, L"JSON Output", cfg.logJsonEnabled); sy += 28;
      DrawToggleRow(sx, sy, sw, L"Plain Output", cfg.logPlainEnabled); sy += 28;
      DrawToggleRow(sx, sy, sw, L"Deduplicate Logs", cfg.logDeduplicate); sy += 28;
      DrawToggleRow(sx, sy, sw, L"Pause Live Logs", cfg.pauseLiveLogs); sy += 28;

      DrawSettingRow(sx, sy, sw, L"Visible Lines", std::to_wstring(cfg.logVisibleLines), 41); sy += 28;
      DrawSettingRow(sx, sy, sw, L"Flush Interval", std::to_wstring(cfg.logFlushIntervalMs) + L"ms", 42); sy += 28;
      DrawSettingRow(sx, sy, sw, L"Retention Days", std::to_wstring(cfg.logRetentionDays), 43); sy += 28;

      RECT logInfo = R(c, sx, sy + 4, sw, 40);
      Fill(dc, logInfo, kWin98White);
      Win98Bevel(dc, logInfo, true);
      int logCount = ctx.logs ? static_cast<int>(ctx.logs->size()) : 0;
      Text(dc, R(c, sx + 8, sy + 8, sw - 16, 14), L"Log buffer: " + std::to_wstring(logCount) + L" entries",
           c.fonts->smallFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, sx + 8, sy + 24, sw - 16, 14), L"Max file size: " + Fixed(static_cast<double>(cfg.logMaxFileBytes) / 1048576.0, 1) + L"MB",
           c.fonts->smallFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    } else if (selectedCat == 4) {
      Text(dc, R(c, sx, sy, sw, 20), L"Security / SCRAM", c.fonts->titleBar, kWin98Red, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      sy += 28;
      Divider(dc, c, sx, sy, sx + sw);
      sy += 8;

      RECT dangerBg = R(c, sx, sy, sw, 80);
      Fill(dc, dangerBg, RGB(255, 240, 240));
      Win98Bevel(dc, dangerBg, true);
      Text(dc, R(c, sx + 8, sy + 8, sw - 16, 16), L"\u26A0 SCRAM! Emergency Mechanism", c.fonts->titleBar, kWin98Red,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, sx + 8, sy + 28, sw - 16, 14), L"SCRAM monitors system integrity and triggers",
           c.fonts->smallFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, sx + 8, sy + 44, sw - 16, 14), L"emergency protocols on critical events.",
           c.fonts->smallFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      sy += 84;

      int riskLevel = 0;
      if (s.cpuCoreTempC > 85.0) riskLevel += 2;
      else if (s.cpuCoreTempC > 70.0) riskLevel += 1;
      if (s.gpuPct > 90.0) riskLevel += 2;
      else if (s.gpuPct > 75.0) riskLevel += 1;
      if (s.sehExceptionCount > 0 || s.accessViolationCount > 0) riskLevel += 3;
      if (s.unsignedDriverCount > 0) riskLevel += 1;
      riskLevel = (std::min)(riskLevel, 10);

      RECT riskBar = R(c, sx, sy, sw, 28);
      Fill(dc, riskBar, kWin98White);
      Win98Bevel(dc, riskBar, true);
      int riskW = sw - 4;
      int riskFill = static_cast<int>(riskW * riskLevel / 10.0);
      RECT riskFillR = { riskBar.left + 2, riskBar.top + 2, riskBar.left + 2 + riskFill, riskBar.bottom - 2 };
      COLORREF riskColor = riskLevel <= 2 ? kWin98Navy : (riskLevel <= 5 ? RGB(180, 120, 0) : kWin98Red);
      Fill(dc, riskFillR, riskColor);
      Text(dc, R(c, sx + 4, sy + 4, sw - 8, 20), L"Risk Level: " + std::to_wstring(riskLevel) + L"/10", c.fonts->menuFont,
           riskLevel <= 2 ? kWin98Navy : (riskLevel <= 5 ? RGB(180, 120, 0) : kWin98Red),
           DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      sy += 28;

      DrawToggleRow(sx, sy, sw, L"Notifications Enabled", cfg.notificationsEnabled); sy += 28;
      DrawToggleRow(sx, sy, sw, L"Sound Alerts", cfg.soundEnabled); sy += 28;

      RECT scramInfo = R(c, sx, sy + 4, sw, 80);
      Fill(dc, scramInfo, kWin98White);
      Win98Bevel(dc, scramInfo, true);
      Text(dc, R(c, sx + 8, sy + 8, sw - 16, 14), L"Security Checks:", c.fonts->smallFont, kWin98DarkGray,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, sx + 8, sy + 24, sw - 16, 14), L"SEH Exceptions: " + std::to_wstring(s.sehExceptionCount) +
           L"  |  Access Violations: " + std::to_wstring(s.accessViolationCount),
           c.fonts->smallFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, sx + 8, sy + 40, sw - 16, 14), L"Unsigned Drivers: " + std::to_wstring(s.unsignedDriverCount) +
           L"  |  Hooks: " + std::to_wstring(s.hookModulesDetected),
           c.fonts->smallFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, sx + 8, sy + 56, sw - 16, 14), L"Self Integrity: " + std::to_wstring(s.selfSignatureValid >= 0 ? (s.selfSignatureValid ? 1 : 0) : -1) +
           L"  |  Debug Ports: " + std::to_wstring(s.debugPortActive),
           c.fonts->smallFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    } else if (selectedCat == 5) {
      Text(dc, R(c, sx, sy, sw, 20), L"About MONIX", c.fonts->titleBar, kWin98Navy, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      sy += 28;
      Divider(dc, c, sx, sy, sx + sw);
      sy += 12;

      RECT logoBg = R(c, sx, sy, sw, 80);
      for (int lx = logoBg.left; lx < logoBg.right; ++lx) {
        float t = static_cast<float>(lx - logoBg.left) / static_cast<float>(logoBg.right - logoBg.left);
        int lr = static_cast<int>(0 + t * 20.0);
        int lg = static_cast<int>(0 + t * 20.0);
        int lb = static_cast<int>(128 + t * 40.0);
        RECT col = { lx, logoBg.top, lx + 1, logoBg.bottom };
        Fill(dc, col, RGB(lr, lg, lb));
      }
      Win98Bevel(dc, logoBg, true);
      Text(dc, R(c, sx + 16, sy + 8, sw - 32, 28), L"MONIX", c.fonts->titleBar, kWin98White,
           DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, sx + 16, sy + 36, sw - 32, 18), L"System Monitor & Kernel Inspector", c.fonts->menuFont, RGB(150, 180, 255),
           DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, sx + 16, sy + 56, sw - 32, 14), L"MONIX SYSTEM MONITOR", c.fonts->smallFont, RGB(120, 150, 220),
           DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      sy += 96;

      if (c.assets->icons) {
        RECT iconsStrip = { X(c, sx + (sw - 104) / 2), Y(c, sy - 13), X(c, sx + (sw - 104) / 2 + 104), Y(c, sy - 4) };
        BlitAsset(dc, c.assets->icons, iconsStrip);
      }

      RECT aboutInfo = R(c, sx, sy, sw, 180);
      Fill(dc, aboutInfo, kWin98White);
      Win98Bevel(dc, aboutInfo, true);

      auto AboutLine = [&](int y, const std::wstring& label, const std::wstring& value) {
        Text(dc, R(c, sx + 8, y, 200, 16), label, c.fonts->smallFont, kWin98DarkGray, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        Text(dc, R(c, sx + 220, y, sw - 236, 16), value, c.fonts->smallFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
      };

      AboutLine(sy + 8, L"Renderer:", ctx.rendererName.empty() ? L"N/A" : ctx.rendererName);
      AboutLine(sy + 26, L"Shader:", ctx.shaderName.empty() ? L"N/A" : ctx.shaderName);
      AboutLine(sy + 44, L"CPU:", std::string(s.cpuBrand).empty() ? L"Unknown" : [] (const char* b) { return std::wstring(b, b + strlen(b)); } (s.cpuBrand));
      AboutLine(sy + 62, L"Cores:", s.cpuCores > 0 && s.cpuLogicalCpus > 0 ?
        std::to_wstring(s.cpuCores) + L" physical / " + std::to_wstring(s.cpuLogicalCpus) + L" logical" : L"N/A");
      AboutLine(sy + 80, L"GPU:", s.gpuModel.empty() ? std::wstring(L"Unknown") : s.gpuModel);
      AboutLine(sy + 98, L"VRAM:", s.gpuVramTotalBytes > 0 ? FormatBytes(s.gpuVramTotalBytes) : std::wstring(L"N/A"));
      AboutLine(sy + 116, L"RAM:", s.ramTotalBytes > 0 ? FormatBytes(s.ramTotalBytes) : std::wstring(L"N/A"));
      AboutLine(sy + 134, L"Display:", s.displayWidth > 0 && s.displayHeight > 0 ?
        std::to_wstring(s.displayWidth) + L"x" + std::to_wstring(s.displayHeight) +
          (s.displayRefreshRateHz > 0 ? L" @ " + std::to_wstring(s.displayRefreshRateHz) + L"Hz" : L"") :
        L"N/A");
      AboutLine(sy + 152, L"BIOS:", s.biosVersion.empty() ? L"Unknown" : s.biosVersion);
    }
  }
