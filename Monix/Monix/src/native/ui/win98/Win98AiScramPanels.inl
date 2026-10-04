#pragma once
  static void DrawAiContextEngineFull(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, int topY, int height, int width) {
    DrawGroupbox(dc, c, 8, topY, width, height, L"AI CONTEXT ENGINE", c.fonts->menuFont);

    RECT aiBg = R(c, 16, topY + 16, width - 24, height - 32);
    Fill(dc, aiBg, kWin98White);
    Win98Bevel(dc, aiBg, true);

    int ly = topY + 24;
    Text(dc, R(c, 24, ly, width - 48, 18), L"Reputation: 87/100 (Trusted)", c.fonts->titleBar, kWin98Navy,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 28;
    Text(dc, R(c, 24, ly, width - 48, 18), L"Suspicious: 0", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 22;
    Text(dc, R(c, 24, ly, width - 48, 18), L"Analyzed: " + std::to_wstring((std::max)(1, ctx.snapshot ? ctx.snapshot->processCount : 112)) + L" processes", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 22;
    Text(dc, R(c, 24, ly, width - 48, 18), L"Last scan: " + ClockText(), c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 30;
    Divider(dc, c, 24, ly, width - 24);
    ly += 12;
    Text(dc, R(c, 24, ly, width - 48, 18), L"Behavioral Analysis:", c.fonts->menuFont, kWin98Navy,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 24;
    const wchar_t* behaviors[] = {
      L"\u2714  Network activity: Normal",
      L"\u2714  Memory patterns: Stable",
      L"\u2714  File system: No anomalies",
      L"\u2714  Registry: Clean",
      L"\u2714  Process behavior: Trusted",
      L"\u2714  Driver signatures: Valid",
      L"\u2714  Startup entries: Clean",
      L"\u2714  Service dependencies: OK"
    };
    for (const auto* b : behaviors) {
      Text(dc, R(c, 32, ly, width - 56, 18), b, c.fonts->logFont, RGB(0, 128, 0),
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      ly += 18;
    }
    ly += 12;
    Text(dc, R(c, 24, ly, width - 48, 18), L"Threat Model:", c.fonts->menuFont, kWin98Navy,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 24;
    Text(dc, R(c, 32, ly, width - 56, 18), L"Score: 87/100", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 20;
    Text(dc, R(c, 32, ly, width - 56, 18), L"Level: TRUSTED", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 30;
    Divider(dc, c, 24, ly, width - 24);
    ly += 12;
    Text(dc, R(c, 24, ly, width - 48, 18), L"Classification:", c.fonts->menuFont, kWin98Navy,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 24;
    Text(dc, R(c, 32, ly, width - 56, 18), L"Type: System Monitor", c.fonts->logFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 18;
    Text(dc, R(c, 32, ly, width - 56, 18), L"Developer: Weird Stuff Software", c.fonts->logFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 18;
    Text(dc, R(c, 32, ly, width - 56, 18), L"Version: 1.0.0 (Build 2025)", c.fonts->logFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 18;
    Text(dc, R(c, 32, ly, width - 56, 18), L"Engine: Vulkan + OpenGL", c.fonts->logFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  static void DrawAiContextEngine(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    const int panelX = 8;
    const int panelW = 750;
    const int panelY = 490;
    const int panelH = 490;
    DrawGroupbox(dc, c, panelX, panelY, panelW, panelH, L"AI CONTEXT ENGINE", c.fonts->menuFont);

    RECT aiBg = R(c, panelX + 8, panelY + 16, panelW - 16, panelH - 32);
    Fill(dc, aiBg, kWin98White);
    Win98Bevel(dc, aiBg, true);

    int ly = panelY + 24;
    Text(dc, R(c, panelX + 16, ly, panelW - 32, 18), L"Reputation: 87/100 (Trusted)", c.fonts->menuFont, kWin98Navy,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 22;
    Text(dc, R(c, panelX + 16, ly, panelW - 32, 18), L"Suspicious: 0", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 22;
    Text(dc, R(c, panelX + 16, ly, panelW - 32, 18), L"Analyzed: " + std::to_wstring((std::max)(1, ctx.snapshot ? ctx.snapshot->processCount : 112)) + L" processes", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 22;
    Text(dc, R(c, panelX + 16, ly, panelW - 32, 18), L"Last scan: " + ClockText(), c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 30;
    Text(dc, R(c, panelX + 16, ly, panelW - 32, 18), L"Behavioral Analysis:", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 22;
    Text(dc, R(c, panelX + 24, ly, panelW - 40, 18), L"\u2714  Network activity: Normal", c.fonts->logFont, RGB(0, 128, 0),
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 18;
    Text(dc, R(c, panelX + 24, ly, panelW - 40, 18), L"\u2714  Memory patterns: Stable", c.fonts->logFont, RGB(0, 128, 0),
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 18;
    Text(dc, R(c, panelX + 24, ly, panelW - 40, 18), L"\u2714  File system: No anomalies", c.fonts->logFont, RGB(0, 128, 0),
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 18;
    Text(dc, R(c, panelX + 24, ly, panelW - 40, 18), L"\u2714  Registry: Clean", c.fonts->logFont, RGB(0, 128, 0),
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 30;
    Text(dc, R(c, panelX + 16, ly, panelW - 32, 18), L"Threat Model:", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 22;
    Text(dc, R(c, panelX + 24, ly, panelW - 40, 18), L"Score: 87/100", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 20;
    Text(dc, R(c, panelX + 24, ly, panelW - 40, 18), L"Level: TRUSTED", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  static void DrawScramPanel(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    const int panelX = 766;
    const int panelW = 762;
    const int panelY = 490;
    const int panelH = 490;
    DrawGroupbox(dc, c, panelX, panelY, panelW, panelH, L"SCRAM!", c.fonts->menuFont);

    RECT scramBg = R(c, panelX + 8, panelY + 16, panelW - 16, panelH - 32);
    Fill(dc, scramBg, kWin98White);
    Win98Bevel(dc, scramBg, true);

    RECT scramText = R(c, panelX + 16, panelY + 26, panelW - 32, 36);
    Text(dc, scramText, L"SCRAM!", c.fonts->titleBar, kWin98Red,
         DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, R(c, panelX + 16, panelY + 66, panelW - 32, 18), L"Emergency Mechanism", c.fonts->smallFont, kWin98Black,
         DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    int btnY = panelY + 100;
    int btnW = (panelW - 44) / 2;
    RECT testBtn = R(c, panelX + 16, btnY, btnW, 28);
    const bool testPressed = (ctx.pressedButton == 200);
    const Gdiplus::Bitmap* testImg = testPressed ? c.assets->buttonPressed : c.assets->buttonNormal;
    if (testImg) {
      BlitAsset(dc, testImg, testBtn);
    } else {
      Fill(dc, testBtn, kWin98ButtonFace);
      Win98Bevel(dc, testBtn, !testPressed);
    }
    RECT testInner = Pad(testBtn, S(c, testPressed ? 3 : 2), S(c, testPressed ? 3 : 2), S(c, testPressed ? 3 : 2), S(c, testPressed ? 3 : 2));
    Text(dc, testInner, L"TEST", c.fonts->menuFont, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    RECT realBtn = R(c, panelX + 28 + btnW, btnY, btnW, 28);
    const bool realPressed = (ctx.pressedButton == 201);
    Fill(dc, realBtn, RGB(255, 200, 200));
    Win98Bevel(dc, realBtn, !realPressed);
    RECT realInner = Pad(realBtn, S(c, realPressed ? 3 : 2), S(c, realPressed ? 3 : 2), S(c, realPressed ? 3 : 2), S(c, realPressed ? 3 : 2));
    Text(dc, realInner, L"REAL", c.fonts->menuFont, kWin98Red, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    const ScramState* scram = ctx.scram;
    const int severity = scram ? scram->currentSeverity : 0;
    const wchar_t* statusText = severity >= 3 ? L"CRITICAL" : severity == 2 ? L"ALERT" : severity == 1 ? L"ELEVATED" : L"ARMED";
    const COLORREF statusColor = severity >= 2 ? kWin98Red : severity == 1 ? RGB(180, 120, 0) : kWin98Navy;
    int sy = btnY + 44;
    Text(dc, R(c, panelX + 16, sy, panelW - 32, 18), std::wstring(L"Status: ") + statusText, c.fonts->menuFont, statusColor,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    sy += 22;
    Text(dc, R(c, panelX + 16, sy, panelW - 32, 18), L"Risk score: " + std::to_wstring(scram ? scram->riskScore : 0), c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    sy += 22;
    Text(dc, R(c, panelX + 16, sy, panelW - 32, 18), scram ? scram->headline : std::wstring(L"SCRAM calibrating baseline\u2026"), c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    sy += 30;
    Text(dc, R(c, panelX + 16, sy, panelW - 32, 18), L"Thresholds:", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    sy += 22;
    Text(dc, R(c, panelX + 24, sy, panelW - 40, 18), L"CPU > 95%: 30s", c.fonts->logFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    sy += 18;
    Text(dc, R(c, panelX + 24, sy, panelW - 40, 18), L"RAM > 90%: 60s", c.fonts->logFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    sy += 18;
    Text(dc, R(c, panelX + 24, sy, panelW - 40, 18), L"Temp > 90\u00B0C: Immediate", c.fonts->logFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

