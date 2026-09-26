#pragma once
  static void DrawActiveTasks(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    const Snapshot& s = SnapshotOrDefault(ctx);
    const int contentY = 96;
    const int contentH = 894;

    DrawGroupbox(dc, c, 8, contentY, 1520, contentH, L"TASK MANAGER", c.fonts->titleBar);

    RECT toolbarBg = R(c, 16, contentY + 18, 1480, 22);
    Fill(dc, toolbarBg, kWin98ButtonFace);
    Line(dc, X(c, 16), Y(c, contentY + 40), X(c, 1496), Y(c, contentY + 40), kWin98ButtonShadow);

    static const std::array<const wchar_t*, 3> actions {{ L"  End Task  ", L"  End Process  ", L"  Priority \u25BC " }};
    int btnX = 20;
    for (int ai = 0; ai < 3; ++ai) {
      int bw = MeasureTextWidth(dc, actions[ai], static_cast<int>(wcslen(actions[ai])), c.fonts->smallFont) + 16;
      RECT btn = R(c, btnX, contentY + 19, bw, 20);
      const bool isPressed = (ctx.pressedButton == 100 + ai);
      Fill(dc, btn, kWin98ButtonFace);
      Win98Bevel(dc, btn, !isPressed);
      RECT inner = Pad(btn, S(c, isPressed ? 3 : 2), S(c, isPressed ? 3 : 2), S(c, isPressed ? 3 : 2), S(c, isPressed ? 3 : 2));
      Text(dc, inner, actions[ai], c.fonts->smallFont, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      btnX += bw + 6;
    }

    RECT summaryRight = R(c, 400, contentY + 19, 1060, 20);
    std::wstring summaryText = L"Processes: " + std::to_wstring(s.processCount > 0 ? s.processCount : (int)s.processes.size()) +
      L"  |  Threads: " + std::to_wstring(s.threadCount) +
      L"  |  Handles: " + std::to_wstring(s.handleCount);
    Text(dc, summaryRight, summaryText, c.fonts->smallFont, kWin98Black, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    const int tableY = contentY + 42;
    const int tableH = contentH - 84;
    RECT tableBg = R(c, 16, tableY, 1480, tableH);
    Fill(dc, tableBg, kWin98White);
    Win98Bevel(dc, tableBg, true);

    const int headerY = tableY + 2;
    RECT headerBg = R(c, 18, headerY, 1476, 18);
    Fill(dc, headerBg, kWin98ButtonFace);
    Win98Bevel(dc, headerBg, false);

    struct Col { int x; int w; const wchar_t* label; };
    static const std::array<Col, 10> cols {{
      { 20, 48, L"PID" },
      { 70, 240, L"IMAGE NAME" },
      { 312, 55, L"SESSION" },
      { 370, 55, L"CPU%" },
      { 428, 72, L"RAM (KB)" },
      { 502, 50, L"RAM%" },
      { 554, 48, L"GPU%" },
      { 604, 72, L"STATUS" },
      { 678, 68, L"PRIORITY" },
      { 748, 64, L"PPID" }
    }};
    for (int ci = 0; ci < static_cast<int>(cols.size()); ++ci) {
      const auto& col = cols[ci];
      RECT colRect = R(c, col.x, headerY + 1, col.w, 16);
      Fill(dc, colRect, kWin98ButtonFace);
      Win98Bevel(dc, colRect, false);
      Text(dc, R(c, col.x + 4, headerY + 1, col.w - 8, 16), col.label, c.fonts->smallFont, kWin98Black,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      if (ci < static_cast<int>(cols.size()) - 1) {
        Line(dc, X(c, col.x + col.w), Y(c, headerY + 1), X(c, col.x + col.w), Y(c, headerY + 17), kWin98ButtonShadow);
        Line(dc, X(c, col.x + col.w + 1), Y(c, headerY + 1), X(c, col.x + col.w + 1), Y(c, headerY + 17), kWin98ButtonHighlight);
      }
    }
    Line(dc, X(c, 18), Y(c, headerY + 18), X(c, 1492), Y(c, headerY + 18), kWin98ButtonShadow);

    std::vector<ProcessInfo> processes = s.processes;
    if (processes.empty()) {
      processes = {
        { L"explorer.exe", 1840, 4, 1, 1.1, 34000000ull, 0.2, 0, L"Running", L"NORMAL", L"" },
        { L"chrome.exe", 2672, 4, 1, 12.4, 420000000ull, 3.1, 0, L"Running", L"NORMAL", L"" },
        { L"chrome.exe", 3104, 4, 1, 2.8, 89000000ull, 0.5, 0, L"Running", L"NORMAL", L"" },
        { L"chrome.exe", 5520, 4, 1, 1.6, 67000000ull, 0.3, 0, L"Running", L"NORMAL", L"" },
        { L"Discord.exe", 3280, 4, 1, 3.8, 200000000ull, 1.2, 0, L"Running", L"NORMAL", L"" },
        { L"obs64.exe", 6216, 4, 1, 18.0, 820000000ull, 28.0, 0, L"Running", L"HIGH", L"" },
        { L"Spotify.exe", 2104, 4, 1, 0.7, 120000000ull, 0.1, 0, L"Running", L"NORMAL", L"" },
        { L"Monix.exe", 3920, 4, 1, 2.3, 48000000ull, 2.0, 0, L"Running", L"NORMAL", L"" },
        { L"MsMpEng.exe", 1508, 0, 0, 5.6, 110000000ull, 0.0, 0, L"Running", L"HIGH", L"" },
        { L"dwm.exe", 1020, 0, 0, 0.4, 50000000ull, 0.8, 0, L"Running", L"HIGH", L"" },
        { L"svchost.exe", 888, 0, 0, 0.2, 3000000ull, 0.0, 0, L"Running", L"NORMAL", L"" },
        { L"svchost.exe", 1200, 0, 0, 0.1, 8000000ull, 0.0, 0, L"Running", L"NORMAL", L"" },
        { L"lsass.exe", 644, 0, 0, 0.3, 12000000ull, 0.0, 0, L"Running", L"NORMAL", L"" },
        { L"services.exe", 720, 0, 0, 0.2, 9000000ull, 0.0, 0, L"Running", L"NORMAL", L"" },
        { L"csrss.exe", 520, 0, 0, 0.1, 4000000ull, 0.0, 0, L"Running", L"NORMAL", L"" },
        { L"wininit.exe", 492, 0, 0, 0.0, 2000000ull, 0.0, 0, L"Running", L"HIGH", L"" },
        { L"fontdrvhost.exe", 1068, 0, 0, 0.0, 1500000ull, 0.0, 0, L"Running", L"HIGH", L"" },
        { L"smss.exe", 380, 0, 0, 0.0, 1000000ull, 0.0, 0, L"Running", L"HIGH", L"" },
        { L"NvTyServer.exe", 4100, 4, 1, 0.3, 15000000ull, 1.5, 0, L"Running", L"NORMAL", L"" },
        { L"Steam.exe", 7800, 4, 1, 4.2, 280000000ull, 0.8, 0, L"Running", L"NORMAL", L"" },
        { L"notepad.exe", 9120, 4, 1, 0.0, 5000000ull, 0.0, 0, L"Suspended", L"NORMAL", L"" },
        { L"SearchProtocol", 3400, 4, 1, 0.1, 22000000ull, 0.0, 0, L"Running", L"NORMAL", L"" },
        { L"SearchUI.exe", 5500, 4, 1, 0.4, 35000000ull, 0.0, 0, L"Running", L"NORMAL", L"" },
        { L"ShellExperience", 6100, 4, 1, 0.2, 28000000ull, 0.0, 0, L"Running", L"NORMAL", L"" },
        { L"RuntimeBroker.exe", 4800, 4, 1, 0.1, 18000000ull, 0.0, 0, L"Running", L"NORMAL", L"" },
        { L"TextInputHost.exe", 7200, 4, 1, 0.1, 12000000ull, 0.0, 0, L"Running", L"NORMAL", L"" },
        { L"SecurityHealthSy", 2200, 4, 1, 0.3, 45000000ull, 0.0, 0, L"Running", L"NORMAL", L"" },
        { L"ctfmon.exe", 2900, 4, 1, 0.0, 8000000ull, 0.0, 0, L"Running", L"NORMAL", L"" },
        { L"igfxEM.exe", 3300, 4, 1, 0.1, 10000000ull, 0.0, 0, L"Running", L"NORMAL", L"" },
        { L"Memory Compactor", 4400, 0, 0, 0.0, 2000000ull, 0.0, 0, L"Running", L"REALTIME", L"" }
      };
    }
    std::sort(processes.begin(), processes.end(), [](const ProcessInfo& a, const ProcessInfo& b) {
      if (a.cpuPct != b.cpuPct) return a.cpuPct > b.cpuPct;
      return a.ramBytes > b.ramBytes;
    });

    const int rowH = 16;
    const int visibleRows = (tableH - 24) / rowH;
    double ramTotal = s.ramTotalBytes ? BytesToGb(s.ramTotalBytes) : 32.0;
    int ty = headerY + 20;
    const int scrollOffset = ctx.taskScroll;

    for (int i = scrollOffset; i < scrollOffset + visibleRows && i < static_cast<int>(processes.size()); ++i) {
      const ProcessInfo& p = processes[i];
      double ramKb = p.ramBytes / 1024.0;
      double ramPctVal = p.ramBytes > 0 ? BytesToGb(p.ramBytes) * 100.0 / (std::max)(0.1, BytesToGb(s.ramTotalBytes > 0 ? s.ramTotalBytes : 34359738368ull)) : 0.0;

      RECT rowBg = { X(c, 18), Y(c, ty), X(c, 1492), Y(c, ty + rowH) };
      bool isSelected = (p.pid == ctx.selectedTaskPid && ctx.selectedTaskPid != 0);
      if (isSelected) Fill(dc, rowBg, RGB(0, 0, 128));
      else if (i % 2 == 0) Fill(dc, rowBg, kWin98White);
      else Fill(dc, rowBg, RGB(240, 240, 255));

      COLORREF textColor = isSelected ? kWin98White : kWin98Black;
      if (!isSelected) {
        if (p.status.find(L"Suspend") != std::wstring::npos) textColor = RGB(128, 128, 128);
        else if (p.priority == L"HIGH" || p.priority == L"REALTIME") textColor = kWin98Red;
      }

      Text(dc, R(c, 20, ty, 48, rowH), std::to_wstring(p.pid), c.fonts->logFont, isSelected ? kWin98White : kWin98Black,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, 70, ty, 240, rowH), ShortText(p.name, 32), c.fonts->logFont, textColor,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
      Text(dc, R(c, 312, ty, 55, rowH), std::to_wstring(p.sessionId), c.fonts->logFont, textColor,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

      COLORREF cpuColor = isSelected ? kWin98White : kWin98Black;
      if (!isSelected) {
        if (p.cpuPct >= 50.0) cpuColor = kWin98Red;
        else if (p.cpuPct >= 20.0) cpuColor = RGB(180, 120, 0);
      }
      Text(dc, R(c, 370, ty, 55, rowH), Fixed(p.cpuPct, 1), c.fonts->logFont, cpuColor,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, 428, ty, 72, rowH), std::to_wstring(static_cast<int>(ramKb)), c.fonts->logFont, textColor,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

      COLORREF ramColor = isSelected ? kWin98White : kWin98Black;
      if (!isSelected) {
        if (ramPctVal >= 10.0) ramColor = kWin98Red;
        else if (ramPctVal >= 5.0) ramColor = RGB(180, 120, 0);
      }
      Text(dc, R(c, 502, ty, 50, rowH), Fixed(ramPctVal, 1), c.fonts->logFont, ramColor,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

      COLORREF gpuColor = isSelected ? kWin98White : kWin98Black;
      if (!isSelected) {
        if (p.gpuPct >= 50.0) gpuColor = kWin98Red;
        else if (p.gpuPct >= 20.0) gpuColor = RGB(180, 120, 0);
      }
      Text(dc, R(c, 554, ty, 48, rowH), Fixed(p.gpuPct, 1), c.fonts->logFont, gpuColor,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

      COLORREF statusColor = isSelected ? kWin98White : kWin98Black;
      if (!isSelected) {
        std::wstring statusText = p.status.empty() ? L"Running" : p.status;
        if (statusText.find(L"Suspend") != std::wstring::npos) statusColor = RGB(128, 128, 128);
      }
      std::wstring statusText = p.status.empty() ? L"Running" : p.status;
      Text(dc, R(c, 604, ty, 72, rowH), ShortText(statusText, 10), c.fonts->logFont, statusColor,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);

      COLORREF priColor = isSelected ? kWin98White : kWin98Black;
      if (!isSelected) {
        if (p.priority == L"REALTIME") priColor = kWin98Red;
        else if (p.priority == L"HIGH") priColor = RGB(180, 120, 0);
      }
      Text(dc, R(c, 678, ty, 68, rowH), ShortText(p.priority, 8), c.fonts->logFont, priColor,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
      Text(dc, R(c, 748, ty, 64, rowH), std::to_wstring(p.parentPid), c.fonts->logFont, textColor,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

      ty += rowH;
    }

    RECT scrollBar = R(c, 1496, tableY + 20, 14, tableH - 24);
    Fill(dc, scrollBar, kWin98Gray);
    Win98Bevel(dc, scrollBar, true);

    RECT scrollTrackInner = { scrollBar.left + 2, scrollBar.top + 12, scrollBar.right - 2, scrollBar.bottom - 12 };
    Fill(dc, scrollTrackInner, RGB(170, 170, 170));
    HPEN trackPen = CreatePen(PS_SOLID, 1, RGB(150, 150, 150));
    HGDIOBJ oldTP = SelectObject(dc, trackPen);
    for (int ty2 = scrollTrackInner.top + 2; ty2 < scrollTrackInner.bottom - 2; ty2 += 3) {
      MoveToEx(dc, scrollTrackInner.left, ty2, nullptr);
      LineTo(dc, scrollTrackInner.right - 1, ty2);
    }
    SelectObject(dc, oldTP);
    DeleteObject(trackPen);

    RECT scrollUp = R(c, 1498, tableY + 22, 10, 10);
    Fill(dc, scrollUp, kWin98ButtonFace);
    Win98Bevel(dc, scrollUp, false);
    Text(dc, scrollUp, L"\u25B2", c.fonts->smallFont, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    RECT scrollDown = R(c, 1498, tableY + tableH - 14, 10, 10);
    Fill(dc, scrollDown, kWin98ButtonFace);
    Win98Bevel(dc, scrollDown, false);
    Text(dc, scrollDown, L"\u25BC", c.fonts->smallFont, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    int thumbH = (std::max)(20, static_cast<int>(static_cast<float>(tableH - 44) * visibleRows / (std::max)(1, static_cast<int>(processes.size()))));
    int maxScroll = (std::max)(0, static_cast<int>(processes.size()) - visibleRows);
    float scrollRatio = maxScroll > 0 ? static_cast<float>(ctx.taskScroll) / maxScroll : 0.0f;
    int thumbTrackH = tableH - 44 - thumbH;
    int thumbY = tableY + 34 + static_cast<int>(scrollRatio * thumbTrackH);
    RECT scrollThumb = R(c, 1498, thumbY, 10, thumbH);
    Fill(dc, scrollThumb, kWin98ButtonFace);
    Win98Bevel(dc, scrollThumb, false);

    RECT footerBg = R(c, 16, contentY + contentH - 30, 1504, 28);
    Fill(dc, footerBg, kWin98ButtonFace);
    Win98Bevel(dc, footerBg, false);

    double totalRamGb = BytesToGb(s.ramTotalBytes > 0 ? s.ramTotalBytes : 34359738368ull);
    double usedRamGb = BytesToGb(s.ramUsedBytes > 0 ? s.ramUsedBytes : 22000000000ull);
    double cpuTotal = 0.0;
    for (const auto& p : processes) cpuTotal += p.cpuPct;

    std::wstring footerL = L"CPU Usage: " + Fixed(cpuTotal, 0) + L"%";
    std::wstring footerM = L"Physical Memory: " + Fixed(usedRamGb, 1) + L" / " + Fixed(totalRamGb, 1) + L" GB";
    std::wstring footerR = L"Processes: " + std::to_wstring(static_cast<int>(processes.size()));

    Text(dc, R(c, 20, contentY + contentH - 28, 300, 24), footerL, c.fonts->smallFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, R(c, 400, contentY + contentH - 28, 400, 24), footerM, c.fonts->smallFont, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, R(c, 1200, contentY + contentH - 28, 300, 24), footerR, c.fonts->smallFont, kWin98Black, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

