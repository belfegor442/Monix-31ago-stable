#pragma once
  static void DrawEventRowsPage(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& main) {
    constexpr int kVisibleEventRows = 20;
    constexpr int kRowPitch = 24;
    const auto entries = FilteredWindowsEventEntries(ctx);
    const auto rows = BuildEventRows(ctx, kVisibleEventRows, true);
    const std::size_t totalRecords = entries.size();
    const int maxScroll = (std::max)(0, static_cast<int>(totalRecords) - kVisibleEventRows);
    const int scroll = std::clamp(ctx.windowsEventsScroll, 0, maxScroll);
    const int end = static_cast<int>(totalRecords) - scroll;
    const int begin = (std::max)(0, end - kVisibleEventRows);
    const std::size_t firstRecord = rows.empty() ? 0 : static_cast<std::size_t>(begin + 1);
    const std::size_t lastRecord = rows.empty() ? 0 : static_cast<std::size_t>(end);

    RECT filterBar = { main.left + S(c, 16), main.top + S(c, 54), main.right - S(c, 16), main.top + S(c, 80) };
    Fill(dc, filterBar, s_pal->panelDeep);
    Text(dc, { main.left + S(c, 20), main.top + S(c, 54), main.left + S(c, 136), main.top + S(c, 80) },
      L"RECORDS: " + std::to_wstring(totalRecords),
      ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);

    RECT channelFilter = { main.left + S(c, 160), main.top + S(c, 56), main.left + S(c, 318), main.top + S(c, 78) };
    RECT severityFilter = { main.left + S(c, 326), main.top + S(c, 56), main.left + S(c, 460), main.top + S(c, 78) };
    Fill(dc, channelFilter, s_pal->panelSoft);
    Outline(dc, channelFilter, s_pal->green4);
    Fill(dc, severityFilter, s_pal->panelSoft);
    Outline(dc, severityFilter, s_pal->green4);
    Text(dc, channelFilter, L"CHANNEL: " + std::wstring(WindowsEventChannelFilterName(ctx.windowsEventChannelFilter)),
      ctx.fonts.smallText, s_pal->green2, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
    Text(dc, severityFilter, L"LEVEL: " + std::wstring(WindowsEventSeverityFilterName(ctx.windowsEventSeverityFilter)),
      ctx.fonts.smallText, s_pal->green2, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);

    const std::wstring rangeText = rows.empty()
      ? L"SHOWING 0 / 0"
      : L"SHOWING " + std::to_wstring(firstRecord) + L"-" + std::to_wstring(lastRecord) +
        L" / " + std::to_wstring(totalRecords) + L"   WHEEL: SCROLL";
    Text(dc, { main.left + S(c, 470), main.top + S(c, 54), main.right - S(c, 20), main.top + S(c, 80) },
      rangeText, ctx.fonts.smallText, s_pal->green3,
      DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    Line(dc, main.left + S(c, 16), main.top + S(c, 82), main.right - S(c, 16), main.top + S(c, 82), s_pal->green5, 1, PS_DOT);

    const int listLeft = main.left + S(c, 14);
    const int listRight = main.left + S(c, 474);
    const int detailLeft = listRight + S(c, 10);
    const int detailRight = main.right - S(c, 14);
    const int headerTop = main.top + S(c, 88);
    const int rowTop = main.top + S(c, 112);
    const int listBottom = rowTop + kVisibleEventRows * S(c, kRowPitch);

    RECT listHeader = { listLeft, headerTop, listRight, rowTop - S(c, 2) };
    Fill(dc, listHeader, s_pal->panelDeep);
    Outline(dc, listHeader, s_pal->green5);
    Text(dc, { listLeft + S(c, 7), headerTop, listLeft + S(c, 92), rowTop - S(c, 2) },
      L"LEVEL / TIME", ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
    Text(dc, { listLeft + S(c, 98), headerTop, listRight - S(c, 5), rowTop - S(c, 2) },
      L"CHANNEL / PROVIDER / EVENT", ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);

    for (int i = 0; i < static_cast<int>(rows.size()) && i < kVisibleEventRows; ++i) {
      const int y = rowTop + i * S(c, kRowPitch);
      const std::uint64_t eventId = entries[static_cast<std::size_t>(begin + i)]->eventId;
      const bool selected = eventId == ctx.selectedWindowsEventId;
      RECT rowRect = { listLeft, y, listRight, y + S(c, kRowPitch - 1) };
      Fill(dc, rowRect, selected ? s_pal->activeRowGlow :
        ((i % 2) == 0 ? s_pal->panel : s_pal->panelSoft));
      if (selected) Outline(dc, rowRect, s_pal->green3);

      const LogEntry& entry = *entries[static_cast<std::size_t>(begin + i)];
      const std::wstring level = LowerLogText(entry.severity);
      COLORREF levelColor = LogSeverityColor(entry.severity);
      const std::wstring time = WindowsEventMetadataValue(entry.metadata, L"event_time=");
      const std::wstring shortTime = time.empty() ? entry.time : time.substr(time.size() > 8 ? time.size() - 8 : 0);
      Text(dc, { listLeft + S(c, 7), y, listLeft + S(c, 92), y + S(c, kRowPitch - 1) },
        (level.empty() ? L"INFO" : level) + L" " + shortTime, ctx.fonts.smallText, levelColor,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
      const std::wstring channel = WindowsEventMetadataValue(entry.metadata, L"channel=");
      const std::wstring provider = WindowsEventMetadataValue(entry.metadata, L"provider=");
      const std::wstring eventIdText = WindowsEventMetadataValue(entry.metadata, L"event_id=");
      const std::wstring source = (channel.empty() ? entry.domain : channel) + L" / " +
        (provider.empty() ? entry.module : provider) + L" / ID " + (eventIdText.empty() ? L"N/A" : eventIdText);
      Text(dc, { listLeft + S(c, 98), y, listRight - S(c, 5), y + S(c, kRowPitch - 1) },
        source, ctx.fonts.smallText, selected ? s_pal->green : s_pal->green2,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
    }

    if (rows.empty()) {
      RECT empty = { listLeft, rowTop, listRight, listBottom };
      Fill(dc, empty, s_pal->panel);
      Text(dc, empty, L"NO WINDOWS EVENTS CAPTURED / FILTERS MAY HIDE ALL RECORDS",
        ctx.fonts.smallText, s_pal->textDim, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
    }

    RECT details = { detailLeft, headerTop, detailRight, main.bottom - S(c, 22) };
    Fill(dc, details, s_pal->panelDeep);
    Outline(dc, details, s_pal->green4);
    Text(dc, { details.left + S(c, 8), details.top + S(c, 5), details.right - S(c, 8), details.top + S(c, 26) },
      L"WINDOW EVENT DETAILS", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);

    const LogEntry* selectedEntry = nullptr;
    if (ctx.selectedWindowsEventId != 0) {
      const auto found = std::find_if(entries.begin(), entries.end(), [&](const LogEntry* entry) {
        return entry->eventId == ctx.selectedWindowsEventId;
      });
      if (found != entries.end()) selectedEntry = *found;
    }
    if (!selectedEntry && begin < end) selectedEntry = entries[static_cast<std::size_t>(end - 1)];

    if (selectedEntry) {
      const auto field = [&](const wchar_t* label, const std::wstring& value, int row, COLORREF color = s_pal->green2) {
        const int y = details.top + S(c, 34 + row * 24);
        Text(dc, { details.left + S(c, 8), y, details.left + S(c, 86), y + S(c, 22) },
          label, ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
        Text(dc, { details.left + S(c, 90), y, details.right - S(c, 8), y + S(c, 22) },
          value.empty() ? L"N/A" : value, ctx.fonts.smallText, color,
          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
      };
      field(L"CHANNEL", WindowsEventMetadataValue(selectedEntry->metadata, L"channel="), 0);
      field(L"PROVIDER", WindowsEventMetadataValue(selectedEntry->metadata, L"provider="), 1);
      field(L"EVENT ID", WindowsEventMetadataValue(selectedEntry->metadata, L"event_id="), 2);
      field(L"RECORD", WindowsEventMetadataValue(selectedEntry->metadata, L"record_id="), 3);
      field(L"TIME", WindowsEventMetadataValue(selectedEntry->metadata, L"event_time="), 4);
      field(L"LEVEL", selectedEntry->severity, 5, LogSeverityColor(selectedEntry->severity));
      const std::wstring eventPid = WindowsEventMetadataValue(selectedEntry->metadata, L"process_id=");
      const std::wstring eventTid = WindowsEventMetadataValue(selectedEntry->metadata, L"thread_id=");
      field(L"PID / TID",
        (eventPid.empty() ? std::to_wstring(selectedEntry->processId) : eventPid) + L" / " +
        (eventTid.empty() ? std::to_wstring(selectedEntry->threadId) : eventTid), 6);

      const int messageTop = details.top + S(c, 214);
      Text(dc, { details.left + S(c, 8), messageTop, details.right - S(c, 8), messageTop + S(c, 18) },
        L"MESSAGE", ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
      RECT messageRect = { details.left + S(c, 8), messageTop + S(c, 19), details.right - S(c, 8), messageTop + S(c, 120) };
      SetBkMode(dc, TRANSPARENT);
      SetTextColor(dc, s_pal->textPrimary);
      HGDIOBJ oldFont = SelectObject(dc, ctx.fonts.smallText);
      DrawTextW(dc, selectedEntry->message.c_str(), static_cast<int>(selectedEntry->message.size()),
        &messageRect, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX | DT_END_ELLIPSIS);
      SelectObject(dc, oldFont);

      const int metadataTop = messageTop + S(c, 126);
      Text(dc, { details.left + S(c, 8), metadataTop, details.right - S(c, 8), metadataTop + S(c, 18) },
        L"RAW METADATA", ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
      RECT metadataRect = { details.left + S(c, 8), metadataTop + S(c, 19), details.right - S(c, 8), details.bottom - S(c, 8) };
      DrawTextW(dc, selectedEntry->metadata.c_str(), static_cast<int>(selectedEntry->metadata.size()),
        &metadataRect, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX | DT_END_ELLIPSIS);
    } else {
      Text(dc, { details.left + S(c, 8), details.top + S(c, 36), details.right - S(c, 8), details.bottom - S(c, 8) },
        L"SELECT A WINDOWS EVENT TO INSPECT THE CHANNEL, PROVIDER, EVENT ID, RECORD ID AND RAW METADATA.",
        ctx.fonts.smallText, s_pal->textDim, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX, false);
    }
  }
