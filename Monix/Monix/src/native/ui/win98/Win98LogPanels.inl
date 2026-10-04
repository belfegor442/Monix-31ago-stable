#pragma once
  static void DrawLogConsoleLeft(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, int topY, int height, int width) {
    DrawGroupbox(dc, c, 8, topY, width, height, L"LOG CONSOLE", c.fonts->menuFont);

    const int toolbarY = topY + 16;
    const int toolbarH = 24;
    RECT toolbarBg = R(c, 16, toolbarY, width - 18, toolbarH);
    Fill(dc, toolbarBg, kWin98ButtonFace);
    Divider(dc, c, 16, toolbarY + 22, width - 2);

    static const std::array<const wchar_t*, 6> toolBtns {{ L"  CLEAR  ", L"  PAUSE  ", L"  SEARCH  ", L"  JSON  ", L"  CSV  ", L"  COPY  " }};
    int tbX = 20;
    for (int ti = 0; ti < 6; ++ti) {
      int bw = static_cast<int>(MeasureTextWidth(dc, toolBtns[ti], static_cast<int>(wcslen(toolBtns[ti])), c.fonts->smallFont) / c.scale) + 12;
      RECT btn = R(c, tbX, toolbarY + 2, bw, 18);
      const bool isPressed = (ctx.pressedButton == ti);
      const Gdiplus::Bitmap* toolImg = isPressed ? c.assets->buttonPressed : c.assets->buttonNormal;
      if (toolImg) {
        BlitAsset(dc, toolImg, btn);
      } else {
        Fill(dc, btn, kWin98ButtonFace);
        Win98Bevel(dc, btn, !isPressed);
      }
      RECT inner = Pad(btn, S(c, isPressed ? 3 : 2), S(c, isPressed ? 3 : 2), S(c, isPressed ? 3 : 2), S(c, isPressed ? 3 : 2));
      Text(dc, inner, toolBtns[ti], c.fonts->smallFont, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      tbX += bw + 4;
    }

    RECT pausedRect = R(c, width - 200, toolbarY + 2, 160, 18);
    const bool livePressed = (ctx.pressedButton == 6);
    const Gdiplus::Bitmap* liveImg = livePressed ? c.assets->buttonPressed
        : (ctx.livePaused ? c.assets->buttonInactive : c.assets->buttonNormal);
    if (liveImg) {
      BlitAsset(dc, liveImg, pausedRect);
    } else {
      Fill(dc, pausedRect, kWin98ButtonFace);
      Win98Bevel(dc, pausedRect, !livePressed);
    }
    Text(dc, pausedRect, ctx.livePaused ? L"  LIVE [PAUSED]" : L"  LIVE [ACTIVE]", c.fonts->smallFont,
         ctx.livePaused ? RGB(180, 120, 0) : kWin98Navy, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    const int filterY = toolbarY + toolbarH + 2;
    const int filterH = 20;
    RECT filterBg = R(c, 16, filterY, width - 18, filterH);
    Fill(dc, filterBg, kWin98Gray);
    Divider(dc, c, 16, filterY + 18, width - 2);

    int infoCount = 0, warnCount = 0, errorCount = 0, critCount = 0;
    int totalCount = 0;
    std::vector<const LogEntry*> filtered;
    if (ctx.logs && !ctx.logs->empty()) {
      const std::size_t limit = ctx.livePaused
          ? (std::min)(ctx.pausedAtCount, ctx.logs->size())
          : ctx.logs->size();
      totalCount = static_cast<int>(limit);
      filtered.reserve(limit);
      for (std::size_t ei = 0; ei < limit; ++ei) {
        const LogEntry& e = (*ctx.logs)[ei];
        if (e.level == LogLevel::Info) ++infoCount;
        else if (e.level == LogLevel::Warn) ++warnCount;
        else if (e.level == LogLevel::Error) ++errorCount;
        else if (e.level == LogLevel::Critical) ++critCount;
        bool match = false;
        switch (static_cast<LogFilter>(ctx.activeFilter)) {
          case LogFilter::Warn: match = e.level == LogLevel::Warn; break;
          case LogFilter::Err: match = e.level == LogLevel::Error; break;
          case LogFilter::Crit: match = e.level == LogLevel::Critical; break;
          case LogFilter::Net: match = e.domain == L"NETWORK"; break;
          case LogFilter::Kernel: match = e.domain == L"KERNEL"; break;
          case LogFilter::Info: match = e.level == LogLevel::Info; break;
          default: match = true; break;
        }
        if (match) filtered.push_back(&e);
      }
    }

    struct FilterBtn { const wchar_t* label; COLORREF color; int count; };
    FilterBtn filters[] = {
      { L"ALL", kWin98Black, totalCount },
      { L"INFO", kWin98Navy, infoCount },
      { L"WARN", RGB(180, 120, 0), warnCount },
      { L"ERROR", kWin98Red, errorCount },
      { L"CRIT", RGB(200, 0, 0), critCount }
    };
    static constexpr int kFilterMap[] = { 0, 6, 1, 4, 3 };
    int fbX = 20;
    for (int fi = 0; fi < 5; ++fi) {
      wchar_t buf[32];
      swprintf_s(buf, L"%ls (%04d)", filters[fi].label, filters[fi].count);
      int bw = static_cast<int>(MeasureTextWidth(dc, buf, static_cast<int>(wcslen(buf)), c.fonts->smallFont) / c.scale) + 32;
      RECT fbtn = R(c, fbX, filterY + 2, bw, 16);
      const bool isActive = (ctx.activeFilter == kFilterMap[fi]);
      Fill(dc, fbtn, isActive ? kWin98Highlight : kWin98White);
      Win98Bevel(dc, fbtn, !isActive);
      const Gdiplus::Bitmap* radioImg = isActive ? c.assets->ratioSelected : c.assets->ratio;
      if (radioImg) {
        RECT iconRect = { fbtn.left + S(c, 3), fbtn.top + S(c, 2), fbtn.left + S(c, 15), fbtn.top + S(c, 14) };
        BlitAsset(dc, radioImg, iconRect);
      }
      RECT textR = { fbtn.left + S(c, 16), fbtn.top, fbtn.right - S(c, 2), fbtn.bottom };
      Text(dc, textR, buf, c.fonts->smallFont, isActive ? kWin98HighlightText : filters[fi].color,
           DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      fbX += bw + 4;
    }

    const int headerY = filterY + filterH + 1;
    const int headerH = 16;
    RECT headerBg = R(c, 18, headerY, width - 52, headerH);
    Fill(dc, headerBg, kWin98ButtonFace);
    Win98Bevel(dc, headerBg, false);
    struct LogCol { int x; int w; const wchar_t* label; };
    static const std::array<LogCol, 3> logCols {{
      { 20, 120, L"TIME" },
      { 144, 80, L"LEVEL" },
      { 228, width - 290, L"MESSAGE" }
    }};
    for (int ci = 0; ci < 3; ++ci) {
      RECT colRect = R(c, logCols[ci].x, headerY + 1, logCols[ci].w, 14);
      Text(dc, colRect, logCols[ci].label, c.fonts->smallFont, kWin98Black,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    Divider(dc, c, 18, headerY + headerH - 1, width - 34);

    const int consoleTopY = headerY + headerH;
    const int scrollH = height - 48 - (toolbarH + 4 + filterH + 4 + headerH + 4);
    RECT consoleBg = R(c, 16, consoleTopY, width - 30, scrollH);
    Fill(dc, consoleBg, kWin98ConsoleBg);
    Win98Bevel(dc, consoleBg, true);

    RECT scrollBar = R(c, 16 + width - 30, consoleTopY, 14, scrollH);
    if (c.assets->sliderBackground) {
      BlitAsset(dc, c.assets->sliderBackground, scrollBar);
    } else {
      Fill(dc, scrollBar, kWin98Gray);
      Win98Bevel(dc, scrollBar, true);
    }
    RECT scrollBtn = R(c, 16 + width - 28, consoleTopY + 2, 10, 10);
    if (c.assets->buttonNormal) {
      BlitAsset(dc, c.assets->buttonNormal, scrollBtn);
    } else {
      Fill(dc, scrollBtn, kWin98ButtonFace);
      Win98Bevel(dc, scrollBtn, false);
    }
    Text(dc, scrollBtn, L"\u25B2", c.fonts->smallFont, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    RECT scrollBtn2 = R(c, 16 + width - 28, consoleTopY + scrollH - 12, 10, 10);
    if (c.assets->buttonNormal) {
      BlitAsset(dc, c.assets->buttonNormal, scrollBtn2);
    } else {
      Fill(dc, scrollBtn2, kWin98ButtonFace);
      Win98Bevel(dc, scrollBtn2, false);
    }
    Text(dc, scrollBtn2, L"\u25BC", c.fonts->smallFont, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    RECT logTrackInner = { scrollBar.left + 2, scrollBar.top + 12, scrollBar.right - 2, scrollBar.bottom - 12 };
    if (c.assets->sidebarUnderside) {
      FillAssetPattern(dc, logTrackInner, c.assets->sidebarUnderside);
    } else {
      Fill(dc, logTrackInner, RGB(170, 170, 170));
      HPEN logTrackPen = CreatePen(PS_SOLID, 1, RGB(150, 150, 150));
      HGDIOBJ oldLTP = SelectObject(dc, logTrackPen);
      for (int ty2 = logTrackInner.top + 2; ty2 < logTrackInner.bottom - 2; ty2 += 3) {
        MoveToEx(dc, logTrackInner.left, ty2, nullptr);
        LineTo(dc, logTrackInner.right - 1, ty2);
      }
      SelectObject(dc, oldLTP);
      DeleteObject(logTrackPen);
    }

    int logEntryCount = 0;
    if (ctx.logs) {
      logEntryCount = static_cast<int>(ctx.livePaused
          ? (std::min)(ctx.pausedAtCount, ctx.logs->size())
          : ctx.logs->size());
    }
    const int lineH = 17;
    const int filteredCount = static_cast<int>(filtered.size());
    const int maxLines = scrollH / (lineH + 1);
    const int maxScroll = (std::max)(0, filteredCount - maxLines);
    const int scroll = std::clamp(ctx.logScroll, 0, maxScroll);
    int thumbH = (std::min)(scrollH - 24, (std::max)(16, (scrollH - 24) * maxLines / (std::max)(1, filteredCount)));
    float scrollRatio = maxScroll > 0 ? 1.0f - static_cast<float>(scroll) / static_cast<float>(maxScroll) : 1.0f;
    int thumbTrackH = scrollH - 24 - thumbH;
    int thumbY = consoleTopY + 12 + static_cast<int>(scrollRatio * thumbTrackH);
    RECT scrollThumb = R(c, 742, thumbY, 10, thumbH);
    if (c.assets->sliderHandle) {
      BlitAsset(dc, c.assets->sliderHandle, scrollThumb);
    } else {
      Fill(dc, scrollThumb, kWin98ButtonFace);
      Win98Bevel(dc, scrollThumb, false);
    }

    int ly = consoleTopY + 2;
    const int maxX = 16 + width - 56;
    if (!filtered.empty()) {
      const int end = filteredCount - scroll;
      const int start = (std::max)(0, end - maxLines);
      for (int i = start; i < end; ++i) {
        const auto& e = *filtered[i];
        DrawConsoleLine(dc, c, 20, ly, maxX - 20, lineH, e.time, e.severity, e.message, c.fonts->logFont);
        ly += lineH + 1;
        if (ly > consoleTopY + scrollH - 4) break;
      }
    } else {
      const wchar_t* msg = (ctx.logs && !ctx.logs->empty()) ? L"No entries match the current filter." : L"Waiting for live telemetry logs...";
      Text(dc, R(c, 20, consoleTopY + 6, maxX - 20, 40), msg, c.fonts->logFont, kWin98DarkGray,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    const int footerY = consoleTopY + scrollH + 2;
    RECT footerBg = R(c, 16, footerY, width - 18, 20);
    Fill(dc, footerBg, kWin98Gray);
    Win98Bevel(dc, footerBg, false);
    const int logMax = 2048;
    std::wstring footerText = L"Lines: " + std::to_wstring(logEntryCount) + L" / " + std::to_wstring(logMax);
    Text(dc, R(c, 20, footerY + 2, 200, 16), footerText, c.fonts->smallFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    std::wstring footerRight = L"Visible: " + std::to_wstring((std::min)(filteredCount, maxLines)) + L" lines";
    Text(dc, R(c, width - 250, footerY + 2, 220, 16), footerRight, c.fonts->smallFont, kWin98Black,
         DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  static void DrawAlertsRight(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, int topY, int height, int leftW) {
    const int rx = leftW + 16;
    const int rw = 1536 - leftW - 24;
    DrawGroupbox(dc, c, rx, topY, rw, height, L"ALERTS / NOTIFICATIONS", c.fonts->menuFont);

    RECT alertBg = R(c, rx + 8, topY + 16, rw - 16, height - 32);
    Fill(dc, alertBg, kWin98ConsoleBg);
    Win98Bevel(dc, alertBg, true);

    int ly = topY + 22;
    const int lineH = 17;
    int alertCount = 0;
    if (ctx.logs && !ctx.logs->empty()) {
      const int alertLimit = static_cast<int>(ctx.livePaused
          ? (std::min)(ctx.pausedAtCount, ctx.logs->size())
          : ctx.logs->size());
      for (int i = alertLimit - 1; i >= 0 && alertCount < 15; --i) {
        const auto& e = (*ctx.logs)[i];
        bool isAlert = e.level == LogLevel::Warn || e.level == LogLevel::Error ||
                       e.level == LogLevel::Critical;
        if (!isAlert && alertCount > 3) continue;
        const wchar_t* icon = L"\u2139";
        COLORREF col = kWin98Black;
        if (e.level == LogLevel::Error || e.level == LogLevel::Critical) { icon = L"\u2716"; col = RGB(192, 0, 0); }
        else if (e.level == LogLevel::Warn) { icon = L"\u26A0"; col = RGB(180, 130, 0); }
        else if (e.level == LogLevel::Info) { col = RGB(0, 0, 180); }
        wchar_t line[256];
        swprintf_s(line, L"%s %ls", icon, e.message.c_str());
        Text(dc, R(c, rx + 12, ly, rw - 32, lineH), line, c.fonts->logFont, col, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        ly += lineH + 2;
        if (ly > topY + height - 34) break;
        ++alertCount;
      }
    }
    if (alertCount == 0) {
      Text(dc, R(c, rx + 12, ly, rw - 32, lineH), L"\u2714  No active alerts", c.fonts->logFont, RGB(0, 128, 0), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
  }

  static void DrawLogConsole(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    DrawGroupbox(dc, c, 8, 94, 830, 356, L"LOG CONSOLE", c.fonts->menuFont);

    RECT consoleBg = R(c, 16, 110, 814, 338);
    Fill(dc, consoleBg, kWin98ConsoleBg);
    Win98Bevel(dc, consoleBg, true);

    RECT scrollBar = R(c, 822, 110, 16, 228);
    if (c.assets->sliderBackground) {
      BlitAsset(dc, c.assets->sliderBackground, scrollBar);
    } else {
      Fill(dc, scrollBar, kWin98Gray);
      Win98Bevel(dc, scrollBar, true);
    }
    RECT scrollBtn = R(c, 824, 112, 12, 12);
    if (c.assets->buttonNormal) {
      BlitAsset(dc, c.assets->buttonNormal, scrollBtn);
    } else {
      Fill(dc, scrollBtn, kWin98ButtonFace);
      Win98Bevel(dc, scrollBtn, false);
    }
    Text(dc, scrollBtn, L"\u25B2", c.fonts->smallFont, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    RECT scrollBtn2 = R(c, 824, 326, 12, 12);
    if (c.assets->buttonNormal) {
      BlitAsset(dc, c.assets->buttonNormal, scrollBtn2);
    } else {
      Fill(dc, scrollBtn2, kWin98ButtonFace);
      Win98Bevel(dc, scrollBtn2, false);
    }
    Text(dc, scrollBtn2, L"\u25BC", c.fonts->smallFont, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    int ly = 116;
    const int lineH = 17;
    if (ctx.logs && !ctx.logs->empty()) {
      int start = (std::max)(0, static_cast<int>(ctx.logs->size()) - 20);
      for (int i = start; i < static_cast<int>(ctx.logs->size()); ++i) {
        const auto& e = (*ctx.logs)[i];
        DrawConsoleLine(dc, c, 20, ly, 796, lineH, e.time, e.severity, e.message, c.fonts->logFont);
        ly += lineH + 1;
        if (ly > 334) break;
      }
    } else {
      static const std::array<std::tuple<const wchar_t*, const wchar_t*, const wchar_t*>, 14> logs {{
        { L"[12:03:15]", L"[INFO ]", L"Monix initialized successfully." },
        { L"[12:03:15]", L"[INFO ]", L"OS: Windows 98 SE (4.10.2222)" },
        { L"[12:03:15]", L"[INFO ]", L"User: WEIRD\\User" },
        { L"[12:03:16]", L"[INFO ]", L"Monitoring system..." },
        { L"[12:03:16]", L"[OK   ]", L"All systems operational." },
        { L"[12:03:17]", L"[TASK ]", L"explorer.exe (PID: 1840) started." },
        { L"[12:03:18]", L"[TASK ]", L"Monix.exe (PID: 3920) started." },
        { L"[12:03:18]", L"[WARN ]", L"High memory usage detected (78%)." },
        { L"[12:03:19]", L"[NET  ]", L"Connected to 8.8.8.8" },
        { L"[12:03:20]", L"[OK   ]", L"Internet connection stable." },
        { L"[12:03:21]", L"[TEMP ]", L"CPU Temp: 58\u00B0C" },
        { L"[12:03:22]", L"[DISK ]", L"C:\\ Usage: 65% (312GB/476GB)" },
        { L"[12:03:23]", L"[AI   ]", L"Context Engine updated." },
        { L"[12:03:25]", L"[INFO ]", L"Log buffer: 256/2048 lines used." }
      }};
      for (const auto& [ts, lvl, msg] : logs) {
        DrawConsoleLine(dc, c, 20, ly, 796, lineH, ts, lvl, msg, c.fonts->logFont);
        ly += lineH + 1;
        if (ly > 334) break;
      }
    }
  }

