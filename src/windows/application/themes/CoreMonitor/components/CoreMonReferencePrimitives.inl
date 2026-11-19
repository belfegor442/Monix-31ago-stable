#pragma once
  static void RefHorizontalDashes(HDC dc, const Canvas& c, int left, int right, int y,
                                  HBRUSH brush, int dashLength = 8, int pitch = 13,
                                  int thickness = 3) {
    if (!brush) return;
    const int start = X(c, left);
    const int end = X(c, right);
    const int top = Y(c, y);
    const int height = S(c, thickness);
    const int dash = S(c, dashLength);
    const int step = S(c, pitch);
    for (int px = start; px < end; px += step) {
      RECT part { px, top, (std::min)(end, px + dash), top + height };
      FillRect(dc, &part, brush);
    }
  }

  static void RefVerticalDashes(HDC dc, const Canvas& c, int x, int top, int bottom,
                                HBRUSH brush, int dashLength = 8, int pitch = 13,
                                int thickness = 3) {
    if (!brush) return;
    const int left = X(c, x);
    const int end = Y(c, bottom);
    const int width = S(c, thickness);
    const int dash = S(c, dashLength);
    const int step = S(c, pitch);
    for (int py = Y(c, top); py < end; py += step) {
      RECT part { left, py, left + width, (std::min)(end, py + dash) };
      FillRect(dc, &part, brush);
    }
  }

  static void RefPixelFrame(HDC dc, const Canvas& c, int x, int y, int w, int h,
                            COLORREF color = kRefLine) {
    HBRUSH brush = CreateSolidBrush(color);
    if (!brush) return;
    RefHorizontalDashes(dc, c, x, x + w - 2, y, brush);
    RefHorizontalDashes(dc, c, x, x + w - 2, y + h - 2, brush);
    RefVerticalDashes(dc, c, x, y, y + h - 2, brush);
    RefVerticalDashes(dc, c, x + w - 2, y, y + h - 2, brush);
    DeleteObject(brush);
  }

  static void RefPanel(HDC dc, const Canvas& c, int x, int y, int w, int h) {
    Fill(dc, R(c, x, y, w, h), kRefPanel);
    RefPixelFrame(dc, c, x, y, w, h);
  }

  static void RefCaptionPanel(HDC dc, const Canvas& c, int x, int y, int w, int h,
                              const std::wstring& label, HFONT font,
                              COLORREF labelColor = kRefGreen) {
    RefPanel(dc, c, x, y, w, h);
    SIZE extent {};
    HGDIOBJ oldFont = SelectObject(dc, font);
    GetTextExtentPoint32W(dc, label.c_str(), static_cast<int>(label.size()), &extent);
    SelectObject(dc, oldFont);
    const int gapWidth = extent.cx + S(c, 14);
    const int center = X(c, x + w / 2);
    RECT gap { center - gapWidth / 2, Y(c, y) - S(c, 12),
               center + gapWidth / 2, Y(c, y) + S(c, 12) };
    Fill(dc, gap, kRefPanel);
    const int leftEdge = X(c, x + 2);
    const int top = Y(c, y);
    const int dash = S(c, 8);
    const int pitch = S(c, 13);
    const int lineHeight = S(c, 3);
    Fill(dc, RECT { X(c, x), top, X(c, x + w - 2), top + lineHeight }, kRefPanel);
    const int rightEdge = X(c, x + w - 2);
    const int gapLeft = static_cast<int>(gap.left);
    const int gapRight = static_cast<int>(gap.right);
    HBRUSH dashBrush = CreateSolidBrush(kRefLine);
    if (dashBrush) {
      for (int px = leftEdge; px < gapLeft; px += pitch) {
        RECT part { px, top, (std::min)(gapLeft, px + dash), top + lineHeight };
        FillRect(dc, &part, dashBrush);
      }
      for (int px = gapRight; px < rightEdge; px += pitch) {
        RECT part { px, top, (std::min)(rightEdge, px + dash), top + lineHeight };
        FillRect(dc, &part, dashBrush);
      }
      DeleteObject(dashBrush);
    }
    RefText(dc, c, x + 8, y - 11, w - 16, 24, label, font, labelColor, DT_CENTER);
  }

  struct ReferenceFontCacheState {
    HFONT source = nullptr;
    HFONT compact = nullptr;
    HFONT eventSource = nullptr;
    HFONT event = nullptr;
    HFONT logSource = nullptr;
    HFONT log = nullptr;
    HFONT axisSource = nullptr;
    HFONT axis = nullptr;
  };

  static ReferenceFontCacheState& ReferenceFontCache() {
    static ReferenceFontCacheState cache;
    return cache;
  }

  static HFONT RefCompactFont(HFONT source) {
    auto& cache = ReferenceFontCache();
    if (cache.source == source && cache.compact) return cache.compact;
    if (cache.compact) DeleteObject(cache.compact);
    cache.compact = nullptr;
    cache.source = source;
    LOGFONTW face {};
    if (source && GetObjectW(source, sizeof(face), &face) == sizeof(face)) {
      const LONG height = std::max<LONG>(8, std::abs(face.lfHeight) * 14 / 17);
      face.lfHeight = face.lfHeight < 0 ? -height : height;
      cache.compact = CreateFontIndirectW(&face);
    }
    return cache.compact ? cache.compact : source;
  }

  static HFONT RefHeadingFont(const CoreMonitorThemeContext& ctx) {
    return ctx.fonts.headingText ? ctx.fonts.headingText : ctx.fonts.smallText;
  }

  static HFONT RefEventFont(HFONT source) {
    auto& cache = ReferenceFontCache();
    if (cache.eventSource == source && cache.event) return cache.event;
    if (cache.event) DeleteObject(cache.event);
    cache.event = nullptr;
    cache.eventSource = source;
    LOGFONTW face {};
    if (source && GetObjectW(source, sizeof(face), &face) == sizeof(face)) {
      const LONG height = std::max<LONG>(8, std::abs(face.lfHeight) * 13 / 17);
      face.lfHeight = face.lfHeight < 0 ? -height : height;
      cache.event = CreateFontIndirectW(&face);
    }
    return cache.event ? cache.event : source;
  }

  static HFONT RefLogFont(HFONT source) {
    auto& cache = ReferenceFontCache();
    if (cache.logSource == source && cache.log) return cache.log;
    if (cache.log) DeleteObject(cache.log);
    cache.log = nullptr;
    cache.logSource = source;
    LOGFONTW face {};
    if (source && GetObjectW(source, sizeof(face), &face) == sizeof(face)) {
      const LONG height = std::max<LONG>(8, std::abs(face.lfHeight) * 15 / 18);
      face.lfHeight = face.lfHeight < 0 ? -height : height;
      cache.log = CreateFontIndirectW(&face);
    }
    return cache.log ? cache.log : source;
  }

  static HFONT RefAxisFont(HFONT source) {
    auto& cache = ReferenceFontCache();
    if (cache.axisSource == source && cache.axis) return cache.axis;
    if (cache.axis) DeleteObject(cache.axis);
    cache.axis = nullptr;
    cache.axisSource = source;
    LOGFONTW face {};
      if (source && GetObjectW(source, sizeof(face), &face) == sizeof(face)) {
      const LONG height = std::max<LONG>(8, std::abs(face.lfHeight) * 10 / 17);
      face.lfHeight = face.lfHeight < 0 ? -height : height;
      if (face.lfWidth != 0) face.lfWidth = std::max<LONG>(1, face.lfWidth * 10 / 17);
      cache.axis = CreateFontIndirectW(&face);
    }
    return cache.axis ? cache.axis : source;
  }

  static void ReleaseReferenceFont() {
    auto& cache = ReferenceFontCache();
    if (cache.compact) DeleteObject(cache.compact);
    if (cache.event) DeleteObject(cache.event);
    if (cache.log) DeleteObject(cache.log);
    if (cache.axis) DeleteObject(cache.axis);
    cache.compact = nullptr;
    cache.source = nullptr;
    cache.event = nullptr;
    cache.eventSource = nullptr;
    cache.log = nullptr;
    cache.logSource = nullptr;
    cache.axis = nullptr;
    cache.axisSource = nullptr;
  }

  static std::wstring RefCommaNumber(int value) {
    std::wstring text = std::to_wstring(std::max(0, value));
    for (int i = static_cast<int>(text.size()) - 3; i > 0; i -= 3) text.insert(static_cast<std::size_t>(i), L",");
    return text;
  }

  static void RefText(HDC dc, const Canvas& c, int x, int y, int w, int h,
                      const std::wstring& value, HFONT font, COLORREF color,
                      UINT alignment = DT_LEFT) {
    RECT rect = R(c, x, y, w, h);
    RECT phosphor = rect;
    OffsetRect(&phosphor, 0, S(c, 1));
    Text(dc, phosphor, value, font, RGB(30, 77, 23),
      alignment | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
    Text(dc, rect, value, font, color,
      alignment | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
  }

  static COLORREF RefSeverityColor(const std::wstring& text) {
    if (text.find(L"CRIT") != std::wstring::npos || text.find(L"ERROR") != std::wstring::npos ||
        text.find(L"FAIL") != std::wstring::npos || text.find(L"[E]") != std::wstring::npos) return kRefBright;
    if (text.find(L"WARN") != std::wstring::npos || text.find(L"[W]") != std::wstring::npos) return RGB(72, 177, 59);
    if (text.find(L"DEBUG") != std::wstring::npos || text.find(L"[D]") != std::wstring::npos) return kRefDim;
    return kRefGreen;
  }

  static std::vector<const LogEntry*> DashboardEventEntries(const CoreMonitorThemeContext& ctx) {
    const std::vector<LogEntry>* source = ctx.dashboardEvents ? ctx.dashboardEvents : ctx.logs;
    std::vector<const LogEntry*> entries;
    if (!source) return entries;
    const auto filter = static_cast<LogFilter>(std::clamp(ctx.activeFilter, 0, static_cast<int>(LogFilter::Info)));
    std::vector<std::wstring> seen;
    entries.reserve(source->size());
    for (auto it = source->rbegin(); it != source->rend(); ++it) {
      const LogEntry& entry = *it;
      if (!LogMatchesFilter(filter, entry)) continue;
      if (!ctx.visualReferenceMode && entry.message.find(L"ProcessModified") != std::wstring::npos) continue;
      const std::wstring key = entry.domain + L"\n" + entry.severity + L"\n" + entry.message;
      if (std::find(seen.begin(), seen.end(), key) != seen.end()) continue;
      seen.push_back(key);
      entries.push_back(&entry);
    }
    std::reverse(entries.begin(), entries.end());
    return entries;
  }

  static double DashboardSeriesValue(const DashboardTelemetrySample& sample, int series, bool& valid) {
    switch (series) {
      case 0: valid = sample.cpuValid; return sample.cpuPct;
      case 1: valid = sample.ramValid; return sample.ramPct;
      case 2: valid = sample.gpuValid; return sample.gpuPct;
      case 3: valid = sample.vramValid; return sample.vramPct;
      case 4: valid = sample.networkValid; return sample.netDownMBps;
      case 5: valid = sample.networkValid; return sample.netUpMBps;
      default: valid = false; return 0.0;
    }
  }

  static void DrawDashboardHistoryLine(HDC dc, const RECT& plot,
                                       const CoreMonitorThemeContext& ctx, int series,
                                       double maxValue, COLORREF color, bool solid = false) {
    if (!ctx.dashboardHistory || ctx.dashboardHistory->size() < 2 || maxValue <= 0.0) return;
    const ULONGLONG now = GetTickCount64();
    const ULONGLONG start = now > 60000 ? now - 60000 : 0;
    const int saved = SaveDC(dc);
    IntersectClipRect(dc, plot.left, plot.top, plot.right, plot.bottom);
    HPEN pen = CreatePen(solid ? PS_SOLID : PS_DOT, 1, color);
    HGDIOBJ oldPen = pen ? SelectObject(dc, pen) : nullptr;
    bool hasPrevious = false;
    int previousX = 0;
    int previousY = 0;
    ULONGLONG previousTime = 0;
    for (const auto& sample : *ctx.dashboardHistory) {
      if (sample.timestampMs < start || sample.timestampMs > now) continue;
      bool valid = false;
      const double value = DashboardSeriesValue(sample, series, valid);
      if (!valid) { hasPrevious = false; continue; }
      const double elapsed = static_cast<double>(sample.timestampMs - start);
      const int x = plot.left + static_cast<int>(std::lround(elapsed * (plot.right - plot.left) / 60000.0));
      const double normalized = std::clamp(value / maxValue, 0.0, 1.0);
      const int y = plot.bottom - 1 - static_cast<int>(std::lround(normalized * (plot.bottom - plot.top - 2)));
      if (hasPrevious && sample.timestampMs - previousTime <= 2000) {
        MoveToEx(dc, previousX, previousY, nullptr);
        LineTo(dc, x, y);
      } else {
        SetPixelV(dc, x, y, color);
      }
      previousX = x;
      previousY = y;
      previousTime = sample.timestampMs;
      hasPrevious = true;
    }
    if (oldPen) SelectObject(dc, oldPen);
    if (pen) DeleteObject(pen);
    if (saved) RestoreDC(dc, saved);
  }

  static void DrawDashboardMiniBars(HDC dc, const Canvas& c, const RECT& plot,
                                    const CoreMonitorThemeContext& ctx, int series,
                                    COLORREF color) {
    const auto* history = ctx.dashboardMiniHistory ? ctx.dashboardMiniHistory : ctx.dashboardHistory;
    if (!history || history->empty()) return;
    const ULONGLONG now = GetTickCount64();
    const ULONGLONG start = now > 60000 ? now - 60000 : 0;
    const int saved = SaveDC(dc);
    IntersectClipRect(dc, plot.left, plot.top, plot.right, plot.bottom);
    const int plotWidth = static_cast<int>(plot.right - plot.left);
    const int bucketCount = (std::min)(36, (std::max)(1, plotWidth / 4));
    std::vector<double> lastValue(static_cast<std::size_t>(bucketCount), 0.0);
    std::vector<bool> validBucket(static_cast<std::size_t>(bucketCount), false);
    for (const auto& sample : *history) {
      if (sample.timestampMs < start || sample.timestampMs > now) continue;
      bool valid = false;
      const double value = DashboardSeriesValue(sample, series, valid);
      if (!valid) continue;
      const double elapsed = static_cast<double>(sample.timestampMs - start);
      const int bucket = std::clamp(static_cast<int>(elapsed * bucketCount / 60000.0), 0, bucketCount - 1);
      lastValue[static_cast<std::size_t>(bucket)] = std::clamp(value, 0.0, 100.0);
      validBucket[static_cast<std::size_t>(bucket)] = true;
    }
    const int barWidth = (std::max)(1, plotWidth / bucketCount - 1);
    const int cellWidth = S(c, 3);
    const int cellHeight = S(c, 3);
    const int cellGapX = S(c, 1);
    const int cellGapY = S(c, 1);
    const int cellPitchX = cellWidth + cellGapX;
    const int cellPitchY = cellHeight + cellGapY;
    HBRUSH normalBrush = CreateSolidBrush(color);
    HBRUSH brightBrush = CreateSolidBrush(kRefBright);
    for (int bucket = 0; bucket < bucketCount; ++bucket) {
      if (!validBucket[static_cast<std::size_t>(bucket)]) continue;
      const int x = plot.left + bucket * plotWidth / bucketCount;
      const double value = lastValue[static_cast<std::size_t>(bucket)];
      const int barHeight = static_cast<int>(std::lround(value * (plot.bottom - plot.top - 2) / 100.0));
      if (barHeight > 0) {
        const int top = (std::max)(static_cast<int>(plot.top), static_cast<int>(plot.bottom) - 1 - barHeight);
        HBRUSH phosphor = value >= 85.0 ? brightBrush : normalBrush;
        const int right = (std::min)(static_cast<int>(plot.right - 1), x + barWidth);
        for (int cellX = x; phosphor && cellX + cellWidth <= right; cellX += cellPitchX) {
          for (int cellY = static_cast<int>(plot.bottom) - cellHeight;
               cellY >= top; cellY -= cellPitchY) {
            RECT cell { cellX, cellY, cellX + cellWidth, cellY + cellHeight };
            FillRect(dc, &cell, phosphor);
          }
        }
      }
    }
    if (normalBrush) DeleteObject(normalBrush);
    if (brightBrush) DeleteObject(brightBrush);
    if (saved) RestoreDC(dc, saved);
  }

  static void RefBar(HDC dc, const Canvas& c, int x, int y, int w, int h, double pct,
                     int segments = 24, COLORREF fill = kRefGreen) {
    RECT r = R(c, x, y, w, h);
    Fill(dc, r, RGB(0, 13, 3));
    Outline(dc, r, kRefLine, 1, PS_DOT);
    pct = std::clamp(pct, 0.0, 100.0);
    segments = std::clamp(segments, 1, 64);
    const int gap = (std::max)(1, S(c, 1));
    const int pad = (std::max)(1, S(c, 2));
    const int usableW = (r.right - r.left) - pad * 2 - gap * (segments - 1);
    const int pitch = (std::max)(1, usableW / segments);
    const int segW = (std::max)(1, pitch - gap);
    const int innerTop = r.top + (std::max)(1, S(c, 2));
    const int innerBottom = r.bottom - (std::max)(1, S(c, 2));
    const double exactFill = pct * segments / 100.0;
    const int filled = std::clamp(static_cast<int>(std::floor(exactFill)), 0, segments);
    const double partial = exactFill - filled;
    for (int i = 0; i < segments; ++i) {
      RECT seg { r.left + pad + i * pitch, innerTop,
                 r.left + pad + i * pitch + segW, innerBottom };
      const int partialWidth = i == filled && partial > 0.0
        ? static_cast<int>(std::lround(segW * partial)) : segW;
      if (i < filled || (i == filled && partialWidth > 0)) {
        seg.right = (std::min)(seg.right, seg.left + partialWidth);
        Fill(dc, seg, i == filled && partial < 0.38 ? kRefBright : fill);
        if (seg.bottom - seg.top >= 5) {
          const int rowStep = (std::max)(1, S(c, 3));
          for (int scanY = seg.top + rowStep; scanY < seg.bottom - 1; scanY += rowStep)
            Line(dc, seg.left, scanY, seg.right, scanY, RGB(9, 46, 18), 1);
          Line(dc, seg.left, seg.top, seg.right, seg.top, kRefBright, 1);
        }
        Outline(dc, seg, kRefLine, 1, PS_DOT);
      } else {
        const COLORREF dot = RGB(26, 76, 32);
        const int horizontalStep = (std::max)(2, S(c, 3));
        const int verticalStep = (std::max)(1, S(c, 4));
        for (int py = seg.top + 1; py < seg.bottom - 1; py += verticalStep)
          for (int px = seg.left + 1; px < seg.right - 1; px += horizontalStep)
            SetPixelV(dc, px, py, dot);
      }
    }
  }
