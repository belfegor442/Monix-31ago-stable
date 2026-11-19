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

    const Snapshot& s = SnapshotOrDefault(ctx);
    const bool hasHistory = (ctx.cpuHistory && ctx.cpuHistory->size() >= 2) ||
      (ctx.gpuHistory && ctx.gpuHistory->size() >= 2) ||
      (ctx.ramHistory && ctx.ramHistory->size() >= 2);
    DrawHistoryLine(dc, plot, ctx.cpuHistory, 100.0, s_pal->green);
    DrawHistoryLine(dc, plot, ctx.gpuHistory, 100.0,
      s_pal->useRoundedPanels ? RGB(36, 210, 128) : s_pal->accent);
    DrawHistoryLine(dc, plot, ctx.ramHistory, 100.0,
      s_pal->useRoundedPanels ? s_pal->accent : s_pal->green2);
    if (!hasHistory) {
      Text(dc, plot, L"COLLECTING SAMPLES", ctx.fonts.smallText, s_pal->green3,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    const bool cpuValid = s.cpuSampleValid;
    const bool gpuValid = s.gpuPctValid == 1;
    const bool ramValid = s.ramSampleValid && s.ramTotalBytes > 0;
    const double cpu = cpuValid ? std::clamp(s.cpuPct, 0.0, 100.0) : 0.0;
    const double gpu = gpuValid ? std::clamp(s.gpuPct, 0.0, 100.0) : 0.0;
    const double ram = ramValid ? BytesToGb(s.ramUsedBytes) * 100.0 / std::max(0.1, BytesToGb(s.ramTotalBytes)) : 0.0;
    const std::array<std::wstring, 3> legend {
      L"--- CPU   " + (cpuValid ? Fixed(cpu, 0) + L"%" : L"N/A"),
      L"--- GPU   " + (gpuValid ? Fixed(gpu, 0) + L"%" : L"N/A"),
      L"--- RAM   " + (ramValid ? Fixed(ram, 0) + L"%" : L"N/A")
    };
    const std::array<COLORREF, 3> legendColors {
      s_pal->green,
      s_pal->useRoundedPanels ? RGB(36, 210, 128) : s_pal->accent,
      s_pal->useRoundedPanels ? s_pal->accent : s_pal->green2
    };
    const int legX = panel.right - S(c, 164);
    const int legY = panel.top + S(c, 50);
    for (int i = 0; i < static_cast<int>(legend.size()); ++i) {
      TextLine(dc, c, legX, legY + i * 18, 80, legend[i], ctx.fonts.smallText, ctx.fonts.smallLineHeight, legendColors[i]);
    }
  }

  static void DrawHistoryLine(HDC dc, const RECT& plot, const std::vector<double>* values, double maxValue, COLORREF color) {
    if (!values || values->size() < 2 || maxValue <= 0.0) {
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

  static void DrawMiniBars(HDC dc, const Canvas& c, const RECT& rect, const std::vector<double>* values, double maxValue, HFONT font) {
    Fill(dc, rect, s_pal->panelDeep);
    if (!values || values->size() < 2) {
      Text(dc, rect, L"COLLECTING SAMPLES", font, s_pal->green3,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      return;
    }
    const int bars = 28;
    const int gap = S(c, 2);
    const int barW = std::max(1, static_cast<int>((rect.right - rect.left - gap * (bars - 1)) / bars));
    const int sampleCount = std::min(bars, static_cast<int>(values->size()));
    for (int i = 0; i < bars; ++i) {
      if (i < bars - sampleCount) continue;
      const int idx = static_cast<int>(values->size()) - sampleCount + (i - (bars - sampleCount));
      const double value = (*values)[std::min<std::size_t>(values->size() - 1, static_cast<std::size_t>(idx))];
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

  static void DrawSegmentedBar(HDC dc, const Canvas& c, const RECT& rect, double pct, int segments,
                               COLORREF fillColor = CLR_INVALID) {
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
        const COLORREF base = fillColor == CLR_INVALID ? s_pal->green : fillColor;
        COLORREF fill = (pct > 85.0 && i >= segments - 3) ? s_pal->warn :
          (i < filled - 1 ? base : s_pal->greenBright);
        Fill(dc, seg, fill);
      } else {
        Fill(dc, seg, s_pal->green5);
      }
    }
  }
