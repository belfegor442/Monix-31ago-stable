#pragma once
  static void DrawTitleBarIcon(HDC dc, const Canvas& c, int x, int y) {
    int sz = S(c, 16);
    RECT iconBg = { X(c, x), Y(c, y), X(c, x) + sz, Y(c, y) + sz };
    Fill(dc, iconBg, kWin98Navy);
    int px = sz / 8;
    if (px < 1) px = 1;
    auto dot = [&](int row, int col, COLORREF col2) {
      RECT r = { iconBg.left + col * px, iconBg.top + row * px,
                  iconBg.left + (col + 1) * px, iconBg.top + (row + 1) * px };
      Fill(dc, r, col2);
    };
    COLORREF w = RGB(255, 255, 255);
    COLORREF g = RGB(0, 200, 0);
    COLORREF b = RGB(100, 180, 255);
    for (int i = 0; i < 8; ++i) { dot(0, i, w); dot(7, i, w); dot(i, 0, w); dot(i, 7, w); }
    dot(1, 1, b); dot(1, 2, g); dot(1, 3, g); dot(1, 4, g); dot(1, 5, g); dot(1, 6, b);
    dot(2, 1, b); dot(2, 2, g); dot(2, 3, w); dot(2, 4, w); dot(2, 5, g); dot(2, 6, b);
    dot(3, 1, b); dot(3, 2, g); dot(3, 3, w); dot(3, 4, w); dot(3, 5, g); dot(3, 6, b);
    dot(4, 1, b); dot(4, 2, g); dot(4, 3, g); dot(4, 4, g); dot(4, 5, g); dot(4, 6, b);
    dot(5, 1, b); dot(5, 2, g); dot(5, 3, g); dot(5, 4, g); dot(5, 5, g); dot(5, 6, b);
    dot(6, 1, b); dot(6, 2, b); dot(6, 3, b); dot(6, 4, b); dot(6, 5, b); dot(6, 6, b);
  }

  static void DrawTitleBar(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    RECT titleBar = R(c, 0, 0, 1536, 28);
    for (int x = titleBar.left; x < titleBar.right; ++x) {
      float t = static_cast<float>(x - titleBar.left) / static_cast<float>(titleBar.right - titleBar.left);
      int r = static_cast<int>(10 + t * 6.0);
      int g = static_cast<int>(36 + t * 16.0);
      int b = static_cast<int>(106 + t * 60.0);
      RECT col = { x, titleBar.top, x + 1, titleBar.bottom };
      Fill(dc, col, RGB(r, g, b));
    }
    DrawTitleBarIcon(dc, c, 3, 5);
    RECT textRect = Pad(titleBar, 2, 24, 2, 120);
    Text(dc, textRect, L"MONIX 1.0.0 - WEIRD STUFF SOFTWARE", c.fonts->titleBar, kWin98White,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    int btnSize = S(c, 18);
    int btnY = Y(c, 4);
    int btnW = S(c, 18);
    RECT btnMin = { titleBar.right - S(c, 66), btnY, titleBar.right - S(c, 48), btnY + btnSize };
    RECT btnMax = { titleBar.right - S(c, 44), btnY, titleBar.right - S(c, 26), btnY + btnSize };
    RECT btnClose = { titleBar.right - S(c, 22), btnY, titleBar.right - S(c, 4), btnY + btnSize };
    const bool minP = (ctx.pressedButton == 300);
    const bool maxP = (ctx.pressedButton == 301);
    const bool closeP = (ctx.pressedButton == 302);
    Fill(dc, btnMin, kWin98ButtonFace);
    Win98Bevel(dc, btnMin, !minP);
    Text(dc, minP ? Pad(btnMin, S(c,1),S(c,1),S(c,1),S(c,1)) : btnMin, L"_", c.fonts->menuFont, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Fill(dc, btnMax, kWin98ButtonFace);
    Win98Bevel(dc, btnMax, !maxP);
    Text(dc, maxP ? Pad(btnMax, S(c,1),S(c,1),S(c,1),S(c,1)) : btnMax, L"\u25A1", c.fonts->menuFont, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Fill(dc, btnClose, kWin98ButtonFace);
    Win98Bevel(dc, btnClose, !closeP);
    Text(dc, closeP ? Pad(btnClose, S(c,1),S(c,1),S(c,1),S(c,1)) : btnClose, L"X", c.fonts->titleBar, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Line(dc, titleBar.left, titleBar.bottom - 1, titleBar.right, titleBar.bottom - 1, kWin98ButtonDkShadow);
  }

  static void DrawMenuBar(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    RECT menuBar = R(c, 0, 28, 1536, 50);
    Fill(dc, menuBar, kWin98Gray);
    static const std::array<const wchar_t*, 4> menus { L"  File  ", L"  View  ", L"  Tools  ", L"  Help  " };
    int x = 4;
    for (int mi = 0; mi < 4; ++mi) {
      RECT item = R(c, x, 29, 70, 19);
      const bool isHovered = (mi == ctx.hoveredMenuIndex);
      if (isHovered) {
        Fill(dc, item, kWin98ButtonFace);
        Win98Bevel(dc, item, true);
      }
      Text(dc, isHovered ? Pad(item, S(c,1),S(c,1),S(c,1),S(c,1)) : item, menus[mi], c.fonts->menuFont, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      x += 70;
    }
    Line(dc, menuBar.left, menuBar.bottom - 1, menuBar.right, menuBar.bottom - 1, kWin98ButtonShadow);
  }

  static bool HitTestMenuBar(const Canvas& c, POINT clientPt, int& menuIndex) {
    double x = (clientPt.x - c.rect.left) / c.scale;
    double y = (clientPt.y - c.rect.top) / c.scale;
    if (y < 29.0 || y > 48.0) return false;
    int idx = static_cast<int>((x - 4.0) / 70.0);
    if (idx < 0 || idx >= 4) return false;
    menuIndex = idx;
    return true;
  }

  static void DrawTabBar(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    RECT tabBar = R(c, 0, 50, 1536, 44);
    Fill(dc, tabBar, kWin98Gray);
    Line(dc, tabBar.left, tabBar.bottom - 1, tabBar.right, tabBar.bottom - 1, kWin98ButtonDkShadow);

    struct TabInfo { const wchar_t* label; COLORREF iconColor; };
    static const std::array<TabInfo, 5> tabs {{
      { L"LOG", kWin98BrightGreen },
      { L"TASKS", RGB(0, 100, 255) },
      { L"USAGE", kWin98Red },
      { L"AI", RGB(200, 100, 255) },
      { L"SETTINGS", kWin98DarkGray }
    }};

    const int activeTab = std::clamp(ctx.menuIndex, 0, 4);
    const int tabW = 110;
    const int tabH = 32;
    const int tabY = 54;
    int tabX = 10;

    for (int i = 0; i < 5; ++i) {
      bool isActive = (i == activeTab);
      int ty = isActive ? tabY : tabY + 4;
      int th = isActive ? tabH : tabH - 4;
      RECT tab = R(c, tabX, ty, tabW, th);

      if (isActive) {
        static constexpr COLORREF kActiveTabFace = RGB(212, 212, 212);
        Fill(dc, tab, kActiveTabFace);
        Line(dc, tab.left, tab.top, tab.right - 1, tab.top, kWin98ButtonHighlight);
        Line(dc, tab.left, tab.top, tab.left, tab.bottom - 1, kWin98ButtonHighlight);
        Line(dc, tab.right - 1, tab.top, tab.right - 1, tab.bottom - 1, kWin98ButtonDkShadow);
        Fill(dc, R(c, tabX + 2, tab.bottom - S(c, 2), tabW - 4, S(c, 2)), kActiveTabFace);
      } else {
        Fill(dc, tab, kWin98ButtonFace);
        Line(dc, tab.left, tab.top, tab.right - 1, tab.top, kWin98ButtonShadow);
        Line(dc, tab.left, tab.top, tab.left, tab.bottom - 1, kWin98ButtonShadow);
        Line(dc, tab.right - 1, tab.top, tab.right - 1, tab.bottom - 1, kWin98ButtonHighlight);
        Line(dc, tab.left, tab.bottom - 1, tab.right - 1, tab.bottom - 1, kWin98ButtonHighlight);
        Fill(dc, R(c, tabX + 2, tab.bottom - S(c, 2), tabW - 4, S(c, 2)), kWin98ButtonFace);
      }

      RECT iconRect = R(c, tabX + 8, ty + 8, 10, 10);
      HBRUSH iconBrush = CreateSolidBrush(tabs[i].iconColor);
      HGDIOBJ oldBrush = SelectObject(dc, iconBrush);
      HGDIOBJ oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
      Rectangle(dc, iconRect.left, iconRect.top, iconRect.right, iconRect.bottom);
      SelectObject(dc, oldPen);
      SelectObject(dc, oldBrush);
      DeleteObject(iconBrush);

      RECT labelRect = R(c, tabX + 24, ty, tabW - 28, th);
      SetBkMode(dc, OPAQUE);
      SetBkColor(dc, isActive ? RGB(212, 212, 212) : kWin98ButtonFace);
      SetTextColor(dc, kWin98Black);
      HGDIOBJ oldF = SelectObject(dc, isActive ? c.fonts->titleBar : c.fonts->menuFont);
      DrawTextW(dc, tabs[i].label, -1, &labelRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      SelectObject(dc, oldF);
      SetBkMode(dc, TRANSPARENT);

      tabX += tabW + 4;
    }

    RECT logoArea = R(c, tabX + 20, 52, 1536 - tabX - 20, 40);
    Text(dc, R(c, tabX + 20, 52, 1536 - tabX - 20, 20), L"MONIX", c.fonts->titleBar, kWin98Navy,
         DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, R(c, tabX + 20, 68, 1536 - tabX - 20, 14), L"SYSTEM MONITOR", c.fonts->menuFont, kWin98DarkGray,
         DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, R(c, tabX + 20, 82, 1536 - tabX - 20, 12), L"\u00A9 WEIRD STUFF SOFTWARE", c.fonts->smallFont, kWin98DarkGray,
         DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  static void DrawStatusBar(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    RECT status = R(c, 0, 994, 1536, 30);
    Fill(dc, status, kWin98Gray);
    Line(dc, status.left, status.top, status.right, status.top, kWin98ButtonHighlight);
    Line(dc, status.left, status.top + 1, status.right, status.top + 1, kWin98ButtonShadow);

    const Snapshot& s = SnapshotOrDefault(ctx);
    const double cpuPct = PercentOr(s.cpuPct, 42.0);
    const double ramPct = s.ramTotalBytes ? BytesToGb(s.ramUsedBytes) * 100.0 / (std::max)(0.1, BytesToGb(s.ramTotalBytes)) : 78.0;

    const int logCount = ctx.logs ? static_cast<int>(ctx.logs->size()) : 256;
    std::wstring sStatus = L"STATUS: MONITORING";
    std::wstring sLogLines = L"LOG LINES: " + std::to_wstring(logCount) + L"/2048";
    std::wstring sCpu = L"CPU: " + Fixed(cpuPct, 0) + L"%";
    std::wstring sRam = L"RAM: " + Fixed(ramPct, 0) + L"%";
    std::wstring sDate = DateTimeText();
    std::wstring labels[5] = { sStatus, sLogLines, sCpu, sRam, sDate };

    int widths[5] = { 300, 250, 180, 180, 600 };
    int px = 2;
    for (int i = 0; i < 5; ++i) {
      RECT pane = { status.left + S(c, px), status.top + S(c, 4), status.left + S(c, px + widths[i] - 4), status.bottom - S(c, 2) };
      Fill(dc, R(c, px + 2, 996, widths[i] - 6, 26), kWin98Gray);
      Win98Bevel(dc, R(c, px + 2, 996, widths[i] - 6, 26), true);
      Text(dc, pane, labels[i], c.fonts->menuFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      if (i < 4) {
        Line(dc, X(c, px + widths[i] - 2), Y(c, 996), X(c, px + widths[i] - 2), Y(c, 1022), kWin98ButtonShadow);
        Line(dc, X(c, px + widths[i] - 1), Y(c, 996), X(c, px + widths[i] - 1), Y(c, 1022), kWin98ButtonHighlight);
      }
      px += widths[i];
    }

    int gripX = 1536 - 20;
    int gripY = 996;
    for (int i = 0; i < 4; ++i) {
      for (int j = 0; j < 4 - i; ++j) {
        int gx = gripX + i * 4 + j * 2;
        int gy = gripY + 16 + i * 3;
        SetPixel(dc, X(c, gx), Y(c, gy), kWin98ButtonShadow);
        SetPixel(dc, X(c, gx) + 1, Y(c, gy), kWin98ButtonHighlight);
        SetPixel(dc, X(c, gx), Y(c, gy) + 1, kWin98ButtonShadow);
        SetPixel(dc, X(c, gx) + 1, Y(c, gy) + 1, kWin98ButtonHighlight);
      }
    }
  }

