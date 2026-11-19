#pragma once
  static void DrawAiContextEngineFull(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, int topY, int height, int width) {
    (void)ctx;
    DrawGroupbox(dc, c, 8, topY, width, height, L"AI CONTEXT ENGINE", c.fonts->menuFont);

    RECT aiBg = R(c, 16, topY + 16, width - 24, height - 32);
    Fill(dc, aiBg, kWin98White);
    Win98Bevel(dc, aiBg, true);
    Text(dc, aiBg, L"NO ANALYSIS DATA AVAILABLE", c.fonts->menuFont, kWin98DarkGray,
         DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  static void DrawAiContextEngine(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    (void)ctx;
    const int panelX = 8;
    const int panelW = 750;
    const int panelY = 490;
    const int panelH = 490;
    DrawGroupbox(dc, c, panelX, panelY, panelW, panelH, L"AI CONTEXT ENGINE", c.fonts->menuFont);

    RECT aiBg = R(c, panelX + 8, panelY + 16, panelW - 16, panelH - 32);
    Fill(dc, aiBg, kWin98White);
    Win98Bevel(dc, aiBg, true);
    Text(dc, aiBg, L"NO ANALYSIS DATA AVAILABLE", c.fonts->menuFont, kWin98DarkGray,
         DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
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
