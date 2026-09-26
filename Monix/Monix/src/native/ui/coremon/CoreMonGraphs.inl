#pragma once
  static void DrawPerformanceGraph(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& panel) {
    Fill(dc, panel, s_pal->panel);
    Outline(dc, panel, s_pal->green3);
    Outline(dc, Pad(panel, S(c,1), S(c,1), S(c,1), S(c,1)), s_pal->green5);
    Text(dc, RECT { panel.left + S(c, 6), panel.top + S(c, 6), panel.right - S(c, 6), panel.top + S(c, 30) },
      L"PERFORMANCE GRAPH (60s)", ctx.fonts.body, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const int plotL = panel.left + S(c, 50);
    const int plotT = panel.top + S(c, 40);
    const int plotR = panel.right - S(c, 170);
    const int plotB = panel.bottom - S(c, 28);
    RECT plot = { plotL, plotT, plotR, plotB };
    Fill(dc, plot, s_pal->chartBg);
    Outline(dc, plot, s_pal->green4);
    for (int i = 1; i < 7; ++i) {
      const int x = plot.left + (plot.right - plot.left) * i / 7;
      Line(dc, x, plot.top, x, plot.bottom, s_pal->green5, 1, PS_DOT);
    }
    for (int i = 1; i < 4; ++i) {
      const int y = plot.top + (plot.bottom - plot.top) * i / 4;
      Line(dc, plot.left, y, plot.right, y, s_pal->green5, 1, PS_DOT);
    }
    const std::array<const wchar_t*, 5> labels { L"100%", L"75%", L"50%", L"25%", L"0%" };
    for (int i = 0; i < 5; ++i) {
      Text(dc, RECT { panel.left + S(c, 4), plot.top + (plot.bottom - plot.top) * i / 4 - S(c, 10), panel.left + S(c, 46), plot.top + (plot.bottom - plot.top) * i / 4 + S(c, 12) },
        labels[i], ctx.fonts.smallText, s_pal->green3, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    const std::array<const wchar_t*, 5> timeLabels { L"-60s", L"-45s", L"-30s", L"-15s", L"NOW" };
    for (int i = 0; i < 5; ++i) {
      const int tx = plot.left + (plot.right - plot.left) * i / 4 - S(c, 16);
      Text(dc, RECT { tx, panel.bottom - S(c, 22), tx + S(c, 40), panel.bottom - S(c, 2) },
        timeLabels[i], ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    DrawHistoryLine(dc, plot, ctx.cpuHistory, 100.0, s_pal->green, 0);
    DrawHistoryLine(dc, plot, ctx.gpuHistory, 100.0, s_pal->accent, 5);
    DrawHistoryLine(dc, plot, ctx.ramHistory, 100.0, s_pal->green2, 11);
    DrawGeneratedLine(dc, plot, 51.0, 16);

    const double cpu = PercentOr(SnapshotOrDefault(ctx).cpuPct, 37.0);
    const double gpu = PercentOr(SnapshotOrDefault(ctx).gpuPct, 42.0);
    const double ram = SnapshotOrDefault(ctx).ramTotalBytes ?
      BytesToGb(SnapshotOrDefault(ctx).ramUsedBytes) * 100.0 / std::max(0.1, BytesToGb(SnapshotOrDefault(ctx).ramTotalBytes)) : 36.8;
    const double vram = SnapshotOrDefault(ctx).gpuVramTotalBytes ?
      BytesToGb(SnapshotOrDefault(ctx).gpuVramUsedBytes) * 100.0 / std::max(0.1, BytesToGb(SnapshotOrDefault(ctx).gpuVramTotalBytes)) : 51.0;
    const std::array<std::wstring, 4> legend {
      L"--- CPU   " + Fixed(cpu, 0) + L"%",
      L"--- GPU   " + Fixed(gpu, 0) + L"%",
      L"--- RAM   " + Fixed(ram, 0) + L"%",
      L"--- VRAM  " + Fixed(vram, 0) + L"%"
    };
    const std::array<COLORREF, 4> legendColors { s_pal->green, s_pal->accent, s_pal->green2, s_pal->green3 };
    const int legX = panel.right - S(c, 164);
    const int legY = panel.top + S(c, 50);
    for (int i = 0; i < 4; ++i) {
      TextLine(dc, c, legX, legY + i * 18, 80, legend[i], ctx.fonts.smallText, ctx.fonts.smallLineHeight, legendColors[i]);
    }
  }

  static void DrawHistoryLine(HDC dc, const RECT& plot, const std::vector<double>* values, double maxValue, COLORREF color, int phase) {
    if (!values || values->size() < 2 || maxValue <= 0.0) {
      DrawGeneratedLine(dc, plot, 40.0 + phase, phase);
      return;
    }
    HRGN clip = CreateRectRgn(plot.left + 1, plot.top + 1, plot.right - 1, plot.bottom - 1);
    SelectClipRgn(dc, clip);
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    const std::size_t begin = values->size() > 72 ? values->size() - 72 : 0;
    const std::size_t count = values->size() - begin;
    for (std::size_t i = 0; i < count; ++i) {
      const double v = std::clamp((*values)[begin + i] / maxValue, 0.0, 1.0);
      const int x = plot.left + static_cast<int>((plot.right - plot.left - 2) * i / std::max<std::size_t>(1, count - 1));
      const int y = plot.bottom - 2 - static_cast<int>((plot.bottom - plot.top - 4) * v);
      if (i == 0) MoveToEx(dc, x, y, nullptr);
      else LineTo(dc, x, y);
    }
    SelectObject(dc, oldPen);
    DeleteObject(pen);
    SelectClipRgn(dc, nullptr);
    DeleteObject(clip);
  }

  static void DrawGeneratedLine(HDC dc, const RECT& plot, double basePct, int phase) {
    std::vector<POINT> pts;
    pts.reserve(64);
    for (int i = 0; i < 64; ++i) {
      const double wave = std::sin((i + phase) * 0.31) * 8.0 + std::sin((i + phase) * 0.77) * 3.0;
      const double pct = std::clamp(basePct + wave, 0.0, 100.0);
      pts.push_back(POINT {
        plot.left + (plot.right - plot.left - 2) * i / 63,
        plot.bottom - 2 - static_cast<int>((plot.bottom - plot.top - 4) * pct / 100.0)
      });
    }
    HPEN pen = CreatePen(PS_SOLID, 1, s_pal->green2);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    for (std::size_t i = 0; i < pts.size(); ++i) {
      if (i == 0) MoveToEx(dc, pts[i].x, pts[i].y, nullptr);
      else LineTo(dc, pts[i].x, pts[i].y);
    }
    SelectObject(dc, oldPen);
    DeleteObject(pen);
  }

  static void DrawMiniBars(HDC dc, const Canvas& c, const RECT& rect, const std::vector<double>* values, double maxValue) {
    Fill(dc, rect, s_pal->panelDeep);
    const int bars = 28;
    const int gap = S(c, 2);
    const int barW = std::max(1, static_cast<int>((rect.right - rect.left - gap * (bars - 1)) / bars));
    for (int i = 0; i < bars; ++i) {
      double value = 20.0 + std::fmod(i * 17 + 13, 46.0);
      if (values && !values->empty()) {
        const int idx = std::max(0, static_cast<int>(values->size()) - bars + i);
        value = (*values)[std::min<std::size_t>(values->size() - 1, static_cast<std::size_t>(idx))];
      }
      const double pct = std::clamp(value / std::max(1.0, maxValue), 0.0, 1.0);
      RECT bar {
        rect.left + i * (barW + gap),
        rect.bottom - std::max(2, static_cast<int>((rect.bottom - rect.top) * pct)),
        rect.left + i * (barW + gap) + barW,
        rect.bottom
      };
      COLORREF barColor = i % 5 == 0 ? s_pal->green : s_pal->green2;
      Fill(dc, bar, barColor);
      if (pct > 0.1) {
        RECT highlight { bar.left, bar.top, bar.right, bar.top + std::max(1, S(c, 2)) };
        Fill(dc, highlight, s_pal->greenBright);
      }
    }
  }

  static void DrawSegmentedBar(HDC dc, const Canvas& c, const RECT& rect, double pct, int segments) {
    Fill(dc, rect, s_pal->panelDeep);
    Outline(dc, rect, s_pal->green4);
    const int filled = std::clamp(static_cast<int>(std::round(pct * segments / 100.0)), 0, segments);
    const int gap = S(c, 2);
    const int pad = S(c, 4);
    const int segW = std::max(2, static_cast<int>((rect.right - rect.left - pad * 2 - gap * (segments - 1)) / segments));
    for (int i = 0; i < segments; ++i) {
      RECT seg {
        rect.left + pad + i * (segW + gap),
        rect.top + S(c, 5),
        rect.left + pad + i * (segW + gap) + segW,
        rect.bottom - S(c, 5)
      };
      if (i < filled) {
        COLORREF fill = (pct > 85.0 && i >= segments - 3) ? s_pal->warn : (i < filled - 1 ? s_pal->green : s_pal->greenBright);
        Fill(dc, seg, fill);
      } else {
        Fill(dc, seg, s_pal->green5);
      }
    }
  }

  static std::vector<ProcessInfo> FallbackProcesses() {
    return {
      { L"chrome.exe", 18472, 0, 0, 12.4, 1932735283ull, 2.0, 0, L"RUNNING", L"NORMAL", L"" },
      { L"Monix.exe", 8216, 0, 0, 4.2, 440401920ull, 8.0, 0, L"RUNNING", L"HIGH", L"" },
      { L"explorer.exe", 4920, 0, 0, 1.8, 220200960ull, 0.0, 0, L"RUNNING", L"NORMAL", L"" },
      { L"Spotify.exe", 15332, 0, 0, 2.1, 335544320ull, 1.0, 0, L"RUNNING", L"NORMAL", L"" },
      { L"Discord.exe", 11156, 0, 0, 3.7, 293601280ull, 2.0, 0, L"RUNNING", L"NORMAL", L"" },
    };
  }

