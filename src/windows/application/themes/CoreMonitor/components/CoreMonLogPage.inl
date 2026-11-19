#pragma once
  static void DrawLogRowsPage(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& main) {
    std::vector<const LogEntry*> entries = FilteredLogEntries(ctx);
    if (ctx.logNewestFirst) std::reverse(entries.begin(), entries.end());

    const std::size_t totalAvailable = ctx.logs
      ? (ctx.livePaused && !ctx.logDemoMode
          ? (std::min)(ctx.pausedAtCount, ctx.logs->size()) : ctx.logs->size())
      : 0;
    int traceCount = 0, debugCount = 0, infoCount = 0, noticeCount = 0;
    int warningCount = 0, errorCount = 0, criticalCount = 0, fatalCount = 0;
    for (std::size_t i = 0; ctx.logs && i < totalAvailable; ++i) {
      const LogEntry* entry = &(*ctx.logs)[i];
      const std::wstring level = LowerLogText(entry->severity);
      if (level == L"trace") ++traceCount;
      else if (level == L"debug") ++debugCount;
      else if (level == L"notice") ++noticeCount;
      else if (level == L"warning" || level == L"warn") ++warningCount;
      else if (level == L"error") ++errorCount;
      else if (level == L"critical") ++criticalCount;
      else if (level == L"fatal") ++fatalCount;
      else ++infoCount;
    }

    const int toolbarTop = main.top + S(c, 55);
    RECT toolbar = { main.left + S(c, 14), toolbarTop, main.right - S(c, 14), toolbarTop + S(c, 27) };
    Fill(dc, toolbar, s_pal->panelDeep);
    Outline(dc, toolbar, s_pal->green5);

    RECT filter = { toolbar.left + S(c, 4), toolbar.top + S(c, 3), toolbar.left + S(c, 94), toolbar.bottom - S(c, 3) };
    Fill(dc, filter, s_pal->panelSoft);
    Outline(dc, filter, s_pal->green4);
    Text(dc, filter, LogFilterName(ctx.activeFilter) + L"  v", ctx.fonts.smallText, s_pal->green2,
      DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);

    RECT search = { toolbar.left + S(c, 100), toolbar.top + S(c, 3), toolbar.left + S(c, 383), toolbar.bottom - S(c, 3) };
    Fill(dc, search, RGB(0, 5, 1));
    Outline(dc, search, ctx.logSearchFocused ? s_pal->green : s_pal->green5);
    const std::wstring searchText = ctx.logSearchQuery.empty()
      ? (ctx.logSearchFocused ? L"> TYPE TO SEARCH" : L"SEARCH  (Ctrl+F)")
      : L"> " + ctx.logSearchQuery;
    Text(dc, Pad(search, S(c, 5), S(c, 1), S(c, 5), S(c, 1)), searchText,
      ctx.fonts.smallText, ctx.logSearchFocused ? s_pal->green : s_pal->textSecondary,
      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);

    struct ToolButton { const wchar_t* label; int width; int action; };
    const ToolButton buttons[] = {
      { ctx.livePaused ? L"RESUME" : L"PAUSE", 54, 1 },
      { L"CLEAR", 48, 0 },
      { L"TXT", 38, 6 },
      { L"JSON", 42, 3 },
      { L"CSV", 38, 4 },
      { L"XML", 38, 7 },
      { L"COPY", 44, 5 }
    };
    int bx = toolbar.left + S(c, 390);
    for (const auto& button : buttons) {
      RECT buttonRect = { bx, toolbar.top + S(c, 3), bx + S(c, button.width), toolbar.bottom - S(c, 3) };
      Fill(dc, buttonRect, s_pal->panel);
      Outline(dc, buttonRect, s_pal->green4);
      const COLORREF buttonColor = button.action == 1 && !ctx.livePaused ? s_pal->warn : s_pal->green2;
      Text(dc, buttonRect, button.label, ctx.fonts.smallText, buttonColor,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
      bx = buttonRect.right + S(c, 3);
    }

    RECT stats = { main.left + S(c, 16), main.top + S(c, 85), main.right - S(c, 16), main.top + S(c, 108) };
    const std::wstring statusLine =
      (ctx.logDemoMode ? L"DEMO / SYNTHETIC DATA" : L"LIVE SESSION") +
      std::wstring(L"   |   MATCH: ") + std::to_wstring(entries.size()) +
      L" / TOTAL: " + std::to_wstring(totalAvailable) +
      L"   |   TRACE " + std::to_wstring(traceCount) +
      L"  DEBUG " + std::to_wstring(debugCount) +
      L"  INFO " + std::to_wstring(infoCount) +
      L"  NOTICE " + std::to_wstring(noticeCount) +
      L"  WARN " + std::to_wstring(warningCount) +
      L"  ERROR " + std::to_wstring(errorCount) +
      L"  CRIT " + std::to_wstring(criticalCount) +
      L"  FATAL " + std::to_wstring(fatalCount);
    Text(dc, stats, statusLine, ctx.fonts.smallText,
      ctx.logDemoMode ? s_pal->warn : s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);

    const int tableX = main.left + S(c, 14);
    const int tableW = S(c, 488);
    const int detailsX = tableX + tableW + S(c, 10);
    const int detailsW = main.right - S(c, 14) - detailsX;
    const int headerY = main.top + S(c, 111);
    const int rowTop = headerY + S(c, 22);
    const int rowPitch = S(c, 22);
    const int visibleRows = 15;
    const int total = static_cast<int>(entries.size());
    const int maxScroll = (std::max)(0, total - visibleRows);
    const int scroll = std::clamp(ctx.logScroll, 0, maxScroll);
    RECT tableHeader = { tableX, headerY, tableX + tableW, rowTop };
    Fill(dc, tableHeader, s_pal->panelDeep);
    Outline(dc, tableHeader, s_pal->green5);

    const int timeW = S(c, 93);
    const int sourceW = S(c, 112);
    const int levelW = S(c, 77);
    Text(dc, { tableX + S(c, 5), headerY, tableX + timeW, rowTop }, L"TIME",
      ctx.fonts.smallText, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
    Text(dc, { tableX + timeW, headerY, tableX + timeW + sourceW, rowTop }, L"SOURCE",
      ctx.fonts.smallText, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
    Text(dc, { tableX + timeW + sourceW, headerY, tableX + timeW + sourceW + levelW, rowTop }, L"LEVEL",
      ctx.fonts.smallText, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
    Text(dc, { tableX + timeW + sourceW + levelW, headerY, tableX + tableW - S(c, 4), rowTop }, L"MESSAGE",
      ctx.fonts.smallText, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);

    const int listBottom = rowTop + visibleRows * rowPitch;
    for (int i = 0; i < visibleRows && scroll + i < total; ++i) {
      const LogEntry& entry = *entries[static_cast<std::size_t>(scroll + i)];
      const int y = rowTop + i * rowPitch;
      RECT row = { tableX, y, tableX + tableW, y + rowPitch };
      const bool selected = entry.eventId == ctx.selectedLogEventId;
      const bool pinned = ctx.pinnedEventIds &&
        std::find(ctx.pinnedEventIds->begin(), ctx.pinnedEventIds->end(), entry.eventId) != ctx.pinnedEventIds->end();
      COLORREF background = selected ? s_pal->activeRowGlow : ((i % 2) == 0 ? s_pal->panel : s_pal->panelSoft);
      Fill(dc, row, background);
      if (selected) Outline(dc, row, s_pal->green3);
      const std::wstring timestamp = entry.time.empty() ? entry.fullTimestamp : entry.time;
      const std::wstring source = entry.domain + (entry.module.empty() ? L"" : L"/" + entry.module);
      const COLORREF severityColor = LogSeverityColor(entry.severity);
      Text(dc, { tableX + S(c, 5), y, tableX + timeW - S(c, 2), y + rowPitch },
        timestamp, ctx.fonts.logText, s_pal->textSecondary,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
      Text(dc, { tableX + timeW, y, tableX + timeW + sourceW - S(c, 2), y + rowPitch },
        pinned ? L"*" + source : source, ctx.fonts.logText, s_pal->green2,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
      Text(dc, { tableX + timeW + sourceW, y, tableX + timeW + sourceW + levelW - S(c, 2), y + rowPitch },
        entry.severity, ctx.fonts.logText, severityColor,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
      Text(dc, { tableX + timeW + sourceW + levelW, y,
                 tableX + tableW - S(c, 5), y + rowPitch },
        entry.message, ctx.fonts.logText, severityColor,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
      if (entry.level == LogLevel::Critical || entry.severity == L"FATAL") {
        Fill(dc, RECT { tableX, y, tableX + S(c, 2), y + rowPitch }, s_pal->error);
      }
    }
    if (entries.empty()) {
      RECT empty = { tableX, rowTop, tableX + tableW, listBottom };
      Fill(dc, empty, s_pal->panel);
      Text(dc, empty, ctx.logSearchQuery.empty()
          ? L"NO EVENTS IN THIS SESSION"
          : L"NO MATCHES — CHECK TEXT, SOURCE, SEVERITY OR DATE RANGE",
        ctx.fonts.smallText, s_pal->textDim, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
    }

    RECT details = { detailsX, headerY, detailsX + detailsW, listBottom };
    Fill(dc, details, s_pal->panelDeep);
    Outline(dc, details, s_pal->green4);
    Text(dc, { details.left + S(c, 8), details.top + S(c, 4), details.right - S(c, 6), details.top + S(c, 24) },
      L"SELECTED EVENT", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);

    const LogEntry* selectedEntry = nullptr;
    if (ctx.selectedLogEventId != 0 && ctx.logs) {
      for (const auto& item : *ctx.logs) {
        if (item.eventId == ctx.selectedLogEventId) { selectedEntry = &item; break; }
      }
    }
    if (!selectedEntry && !entries.empty()) selectedEntry = entries[static_cast<std::size_t>(scroll)];
    if (selectedEntry) {
      int dy = details.top + S(c, 29);
      const int left = details.left + S(c, 8);
      const int right = details.right - S(c, 8);
      auto field = [&](const std::wstring& label, const std::wstring& value, COLORREF color = s_pal->green2) {
        Text(dc, { left, dy, right, dy + S(c, 19) }, label + L": " + value,
          ctx.fonts.smallText, color, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
        dy += S(c, 20);
      };
      const std::wstring selectedSeverity = LowerLogText(selectedEntry->severity);
      field(L"ID", (selectedSeverity == L"warning" || selectedSeverity == L"warn" ||
                    selectedSeverity == L"error")
                    ? std::to_wstring(selectedEntry->eventId) : L"--");
      field(L"TIME", selectedEntry->fullTimestamp);
      field(L"LEVEL", selectedEntry->severity, LogSeverityColor(selectedEntry->severity));
      field(L"SOURCE", selectedEntry->domain);
      field(L"MODULE", selectedEntry->module.empty() ? L"N/A" : selectedEntry->module);
      field(L"SERVICE", selectedEntry->service.empty() ? L"N/A" : selectedEntry->service);
      field(L"PID / TID", std::to_wstring(selectedEntry->processId) + L" / " + std::to_wstring(selectedEntry->threadId));
      field(L"TYPE", EventTypeName(selectedEntry->eventType));
      dy += S(c, 3);
      Text(dc, { left, dy, right, dy + S(c, 18) }, L"MESSAGE",
        ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
      dy += S(c, 18);
      RECT messageRect = { left, dy, right, dy + S(c, 50) };
      SetBkMode(dc, TRANSPARENT);
      SetTextColor(dc, s_pal->textPrimary);
      HGDIOBJ oldFont = SelectObject(dc, ctx.fonts.smallText);
      DrawTextW(dc, selectedEntry->message.c_str(), static_cast<int>(selectedEntry->message.size()),
        &messageRect, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX | DT_END_ELLIPSIS);
      SelectObject(dc, oldFont);
      dy += S(c, 52);
      Text(dc, { left, dy, right, dy + S(c, 18) }, L"METADATA",
        ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
      dy += S(c, 18);
      Text(dc, { left, dy, right, details.bottom - S(c, 5) }, selectedEntry->metadata,
        ctx.fonts.smallText, s_pal->textSecondary,
        DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX | DT_END_ELLIPSIS, false);
    } else {
      Text(dc, { details.left + S(c, 8), details.top + S(c, 36),
                 details.right - S(c, 8), details.bottom - S(c, 8) },
        L"Select a row to inspect its source, timestamp and technical context. Press ENTER for a separate details window.",
        ctx.fonts.smallText, s_pal->textDim, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX, false);
    }

    RECT chart = { tableX, listBottom + S(c, 10), main.right - S(c, 14), main.bottom - S(c, 12) };
    Fill(dc, chart, s_pal->panelDeep);
    Outline(dc, chart, s_pal->green5);
    const ULONGLONG now = GetTickCount64();
    std::array<int, 30> buckets {};
    ULONGLONG recentCount = 0;
    std::size_t estimatedBytes = totalAvailable * sizeof(LogEntry);
    if (ctx.logs) {
      for (const auto& entry : *ctx.logs) {
        estimatedBytes += (entry.message.size() + entry.metadata.size() + entry.domain.size() +
          entry.module.size() + entry.service.size() + entry.severity.size()) * sizeof(wchar_t);
        if (entry.createdTickMs == 0 || entry.createdTickMs > now) continue;
        const ULONGLONG age = now - entry.createdTickMs;
        if (age >= 60000) continue;
        ++recentCount;
        const int bucket = 29 - static_cast<int>(age / 2000);
        if (bucket >= 0 && bucket < static_cast<int>(buckets.size())) ++buckets[static_cast<std::size_t>(bucket)];
      }
    }
    Text(dc, { chart.left + S(c, 8), chart.top + S(c, 3), chart.right - S(c, 8), chart.top + S(c, 22) },
      L"EVENT ACTIVITY / LAST 60 SECONDS     " + std::to_wstring(recentCount) + L" EVENTS     " +
        Fixed(static_cast<double>(recentCount) / 60.0, 2) + L" EVENTS/S     BUFFER EST. " +
        std::to_wstring(estimatedBytes / 1024) + L" KB",
      ctx.fonts.smallText, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
    RECT graph = { chart.left + S(c, 10), chart.top + S(c, 28), chart.right - S(c, 10), chart.bottom - S(c, 18) };
    const int graphHeight = (std::max)(S(c, 20), static_cast<int>(graph.bottom - graph.top));
    const int maxBucket = (std::max)(1, *std::max_element(buckets.begin(), buckets.end()));
    for (int line = 1; line <= 3; ++line) {
      const int gy = graph.bottom - (graphHeight * line / 4);
      Line(dc, graph.left, gy, graph.right, gy, s_pal->green5, 1, PS_DOT);
    }
    const int step = (std::max)(1, static_cast<int>(graph.right - graph.left) / 30);
    const int barWidth = (std::max)(S(c, 2), step - S(c, 3));
    for (int i = 0; i < 30; ++i) {
      const int barHeight = buckets[static_cast<std::size_t>(i)] * (graphHeight - S(c, 3)) / maxBucket;
      RECT bar = { graph.left + i * step, graph.bottom - barHeight,
                   graph.left + i * step + barWidth, graph.bottom };
      if (barHeight > 0) Fill(dc, bar, s_pal->green2);
    }
    Text(dc, { graph.left, chart.bottom - S(c, 16), graph.left + S(c, 55), chart.bottom - S(c, 1) },
      L"-60s", ctx.fonts.smallText, s_pal->textDim, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
    Text(dc, { graph.right - S(c, 55), chart.bottom - S(c, 16), graph.right, chart.bottom - S(c, 1) },
      L"NOW", ctx.fonts.smallText, s_pal->textDim, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
  }
