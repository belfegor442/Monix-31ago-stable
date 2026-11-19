#pragma once
  static void RefDrawSidebar(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    const Snapshot& s = SnapshotOrDefault(ctx);
    RefPanel(dc, c, 49, 89, 229, 289);
    RefText(dc, c, 64, 98, 195, 27, L"MAIN MENU", RefHeadingFont(ctx), kRefGreen);
    static const std::array<const wchar_t*, kMenuCount> labels {
      L"SYSTEM / OVERVIEW", L"HARDWARE", L"PROCESSES", L"PERFORMANCE",
      L"LOG", L"WINDOWS EVENTS", L"NETWORK", L"SETTINGS"
    };
    const int active = std::clamp(ctx.menuIndex, 0, kMenuCount - 1);
    for (int i = 0; i < kMenuCount; ++i) {
      const int y = 136 + i * 26;
      const bool selected = i == active;
      if (selected) Fill(dc, R(c, 59, y, 204, 25), RGB(127, 230, 92));
      RefText(dc, c, 63, y, 196, 25, std::wstring(L"> ") + labels[i],
        ctx.fonts.body, selected ? RGB(0, 15, 3) : kRefGreen);
    }

    RefPanel(dc, c, 34, 390, 234, 179);
    RefText(dc, c, 44, 399, 211, 26, L"MONIX CORE", RefHeadingFont(ctx), kRefGreen);
    const std::wstring renderer = ctx.rendererName.empty() ? L"UNAVAILABLE" : ShortText(ctx.rendererName, 17);
#ifdef NDEBUG
    const std::wstring buildType = L"RELEASE";
#else
    const std::wstring buildType = L"DEBUG";
#endif
    const std::array<std::wstring, 7> core = ctx.visualReferenceMode
      ? std::array<std::wstring, 7> {
        L"ENGINE.....RUNNING", L"RENDERER...VULKAN 1.3", L"BUILD.....DEBUG",
        L"VERSION...0.8.7-dev", L"ARCH......x64", L"THREADS....12", L"UPTIME.....04:17:32"
      }
      : std::array<std::wstring, 7> {
        L"ENGINE....RUNNING", L"RENDERER.." + renderer, L"BUILD....." + buildType,
        L"VERSION..." MONIX_VERSION_W,
#ifdef _WIN64
        L"ARCH......x64",
#else
        L"ARCH......x86",
#endif
        L"THREADS..." + (s.threadCount > 0 ? std::to_wstring(s.threadCount) : L"N/A"),
        L"UPTIME...." + Hms(ctx.appUptimeSeconds)
      };
    for (int i = 0; i < static_cast<int>(core.size()); ++i)
      RefText(dc, c, 44, 425 + i * 20, 211, 20, core[i], RefCompactFont(ctx.fonts.smallText), kRefGreen);

    RefPanel(dc, c, 34, 580, 234, 171);
    RefText(dc, c, 44, 588, 211, 25, L"SYSTEM INFO", RefHeadingFont(ctx), kRefGreen);
    std::wstring cpu = ctx.visualReferenceMode ? L"RYZEN 5 7000" : (s.cpuBrand[0] ? Utf8ToWide(s.cpuBrand) : L"N/A");
    std::size_t cpuModel = cpu.find(L"Ryzen");
    if (cpuModel == std::wstring::npos) cpuModel = cpu.find(L"RYZEN");
    if (cpuModel != std::wstring::npos) cpu = cpu.substr(cpuModel, 12);
    for (wchar_t& ch : cpu) if (ch >= L'a' && ch <= L'z') ch = static_cast<wchar_t>(ch - (L'a' - L'A'));
    std::wstring gpu = ctx.visualReferenceMode ? L"RTX 5060 Ti" : (s.gpuModel.empty() ? L"N/A" : s.gpuModel);
    std::size_t gpuModel = gpu.find(L"RTX");
    if (gpuModel == std::wstring::npos) gpuModel = gpu.find(L"Radeon");
    if (gpuModel == std::wstring::npos) gpuModel = gpu.find(L"RADEON");
    if (gpuModel != std::wstring::npos) gpu = gpu.substr(gpuModel);
    const bool ramValid = s.ramSampleValid && s.ramTotalBytes > 0;
    const std::array<std::wstring, 6> info = ctx.visualReferenceMode
      ? std::array<std::wstring, 6> {
        L"OS..........WINDOWS 11", L"CPU.........RYZEN 5 7000", L"GPU.........RTX 5060 Ti",
        L"RAM.........32 GB DDR5", L"RESOLUTION..1920x1080", L"DRIVER......551.23"
      }
      : std::array<std::wstring, 6> {
        L"OS........." + OperatingSystemText(),
        L"CPU........" + ShortText(cpu, 16),
        L"GPU........" + ShortText(gpu, 16),
        L"RAM........" + (ramValid ? Fixed(BytesToGb(s.ramTotalBytes), 0) + L" GB" : L"N/A"),
        L"RESOLUTION." + (s.displayWidth > 0 && s.displayHeight > 0
          ? std::to_wstring(s.displayWidth) + L"x" + std::to_wstring(s.displayHeight) : L"N/A"),
        L"DRIVER....." + (s.gpuDriverVersion.empty() ? L"UNKNOWN" : ShortText(s.gpuDriverVersion, 13))
      };
    for (int i = 0; i < static_cast<int>(info.size()); ++i)
      RefText(dc, c, 44, 616 + i * 20, 211, 20, info[i], RefCompactFont(ctx.fonts.smallText), kRefGreen);

    RefPanel(dc, c, 34, 762, 234, 174);
    static const std::array<const wchar_t*, 7> mark {
      L"##          ##", L"###        ###", L"####      ####", L"## ##    ## ##",
      L"##  ##  ##  ##", L"##   ####   ##", L"##    ##    ##"
    };
    const int cell = S(c, 8);
    const int left = X(c, 80);
    const int top = Y(c, 830);
    for (int row = 0; row < static_cast<int>(mark.size()); ++row) {
      for (int col = 0; mark[row][col] != 0; ++col) {
        if (mark[row][col] != L'#') continue;
        RECT px { left + col * cell, top + row * cell, left + col * cell + cell - S(c, 1), top + row * cell + cell - S(c, 1) };
        Fill(dc, px, kRefGreen);
      }
    }
  }

  static void RefDrawMetricCard(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx,
                                int x, int w, const std::wstring& label, const std::wstring& value,
                                const std::wstring& leftInfo, const std::wstring& rightInfo,
                                const std::vector<double>* history, double pct, bool segmented,
                                COLORREF valueColor = kRefGreen) {
    RefCaptionPanel(dc, c, x, 136, w, 159, label, RefHeadingFont(ctx));
    RefText(dc, c, x + 8, 166, w - 16, 39, value, ctx.fonts.title, valueColor, DT_CENTER);
    if (segmented) {
      RefBar(dc, c, x + 14, 215, w - 28, 22, pct, 30);
    } else {
      const RECT graph = R(c, x + 12, 212, w - 24, 36);
      Fill(dc, graph, RGB(0, 7, 1));
      const int series = label == L"CPU" ? 0 : label == L"MEMORY" ? 1 : 2;
      if (ctx.dashboardHistory && !ctx.dashboardHistory->empty()) {
        DrawDashboardMiniBars(dc, c, graph, ctx, series, kRefGreen);
      } else {
        DrawMiniBars(dc, c, graph, history, 100.0, ctx.fonts.smallText);
      }
    }
    int leftWidth = w / 2 - 8;
    int rightX = x + w / 2;
    int rightWidth = w / 2 - 8;
    if (label == L"CPU") {
      leftWidth = w - 78;
      rightX = x + w - 70;
      rightWidth = 61;
    } else if (label == L"GPU") {
      leftWidth = 62;
      rightX = x + 68;
      rightWidth = w - 77;
    }
    RefText(dc, c, x + 9, 260, leftWidth, 25, leftInfo, ctx.fonts.smallText, kRefGreen);
    RefText(dc, c, rightX, 260, rightWidth, 25, rightInfo,
      label == L"GPU" ? RefCompactFont(ctx.fonts.smallText) : ctx.fonts.smallText, kRefGreen, DT_RIGHT);
  }

  static void RefDrawNetworkCard(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx,
                                 const Snapshot& s) {
    const int x = 866, w = 180;
    const bool valid = s.networkSampleValid;
    RefCaptionPanel(dc, c, x, 136, w, 159, L"NETWORK", RefHeadingFont(ctx),
      ctx.dashboardActionFocus == 7 ? kRefBright : kRefGreen);
    static const std::array<const wchar_t*, 13> downArrow {
      L".....##......", L".....##......", L".....##......", L".....##......",
      L".....##......", L".....##......", L".....##......", L"..########...",
      L"...######....", L"....####.....", L".....##......", L".............",
      L"............."
    };
    const auto drawArrow = [&](int arrowY, bool down) {
      const int cell = S(c, 2);
      const int arrowX = X(c, x + 14);
      const int arrowTop = Y(c, arrowY);
      HBRUSH brush = CreateSolidBrush(valid ? kRefGreen : kRefDim);
      if (!brush) return;
      for (int row = 0; row < static_cast<int>(downArrow.size()); ++row) {
        const int sourceRow = down ? row : static_cast<int>(downArrow.size()) - 1 - row;
        const wchar_t* bits = downArrow[static_cast<std::size_t>(sourceRow)];
        for (int col = 0; bits[col] != L'\0'; ++col) {
          if (bits[col] != L'#') continue;
          RECT pixel { arrowX + col * cell, arrowTop + row * cell,
                       arrowX + (col + 1) * cell, arrowTop + (row + 1) * cell };
          FillRect(dc, &pixel, brush);
        }
      }
      DeleteObject(brush);
    };
    drawArrow(172, true);
    drawArrow(199, false);
    RefText(dc, c, x + 47, 170, w - 59, 24,
      valid ? RateText(s.netDownBytesPerSec) : L"N/A", ctx.fonts.smallText, valid ? kRefGreen : kRefDim);
    RefText(dc, c, x + 47, 197, w - 59, 24,
      valid ? RateText(s.netUpBytesPerSec) : L"N/A", ctx.fonts.smallText, valid ? kRefGreen : kRefDim);
    const RECT spark = R(c, x + 13, 230, w - 26, 39);
    Fill(dc, spark, RGB(0, 7, 1));
    Line(dc, spark.left, spark.bottom - S(c, 6), spark.right, spark.bottom - S(c, 6), kRefInnerLine, 1, PS_DOT);
    if (valid) {
      DrawDashboardHistoryLine(dc, spark, ctx, 4, 70.0, kRefGreen);
    }
  }

  static void RefDrawPerformance(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx,
                                 const Snapshot& s) {
    RefPanel(dc, c, 278, 310, 783, 226);
    RefText(dc, c, 290, 315, 530, 28, L"PERFORMANCE GRAPH (60s)", RefHeadingFont(ctx), kRefGreen);
    const RECT plot = R(c, 340, 359, 531, 143);
    Fill(dc, plot, RGB(0, 7, 1));
    Outline(dc, plot, kRefInnerLine);
    for (int i = 1; i < 8; ++i) {
      const int x = plot.left + (plot.right - plot.left) * i / 8;
      Line(dc, x, plot.top, x, plot.bottom, kRefGrid, 1, PS_DOT);
    }
    for (int i = 1; i < 4; ++i) {
      const int y = plot.top + (plot.bottom - plot.top) * i / 4;
      Line(dc, plot.left, y, plot.right, y, kRefGrid, 1, PS_DOT);
    }
    const std::array<const wchar_t*, 5> labels { L"100%", L"75%", L"50%", L"25%", L"0%" };
    for (int i = 0; i < 5; ++i) {
      const int y = 359 + 143 * i / 4 - 9;
      RefText(dc, c, 287, y, 47, 18,
        labels[i], ctx.fonts.smallText, kRefDim, DT_RIGHT);
    }
    const std::array<const wchar_t*, 5> times { L"-60s", L"-45s", L"-30s", L"-15s", L"NOW" };
    for (int i = 0; i < 5; ++i) {
      const int px = plot.left + (plot.right - plot.left) * i / 4;
      const int logicalX = static_cast<int>(std::round((px - c.rect.left) / c.scaleX)) - 19;
      RefText(dc, c, logicalX, 503, 43, 20, times[i], ctx.fonts.smallText, kRefDim, DT_CENTER);
    }
    DrawDashboardHistoryLine(dc, plot, ctx, 0, 100.0, kRefGreen);
    DrawDashboardHistoryLine(dc, plot, ctx, 2, 100.0, RGB(72, 177, 59));
    DrawDashboardHistoryLine(dc, plot, ctx, 1, 100.0, RGB(48, 128, 41));
    const double cpu = s.cpuSampleValid ? std::clamp(s.cpuPct, 0.0, 100.0) : 0.0;
    const double gpu = s.gpuPctValid == 1 ? std::clamp(s.gpuPct, 0.0, 100.0) : 0.0;
    const double ram = s.ramSampleValid && s.ramTotalBytes > 0
      ? std::clamp(BytesToGb(s.ramUsedBytes) * 100.0 / BytesToGb(s.ramTotalBytes), 0.0, 100.0) : 0.0;
    const bool vramValid = s.gpuVramTotalBytes > 0;
    const double vram = vramValid
      ? std::clamp(static_cast<double>(s.gpuVramUsedBytes) * 100.0 / s.gpuVramTotalBytes, 0.0, 100.0) : 0.0;
    if (vramValid) DrawDashboardHistoryLine(dc, plot, ctx, 3, 100.0, RGB(34, 91, 30));
    const std::array<std::wstring, 4> legend {
      L"--- CPU   " + (s.cpuSampleValid ? Fixed(cpu, 0) + L"%" : L"N/A"),
      L"--- GPU   " + (s.gpuPctValid == 1 ? Fixed(gpu, 0) + L"%" : L"N/A"),
      L"--- RAM   " + (s.ramSampleValid && s.ramTotalBytes > 0 ? Fixed(ram, 0) + L"%" : L"N/A"),
      vramValid ? L"--- VRAM  " + Fixed(vram, 0) + L"%" : L"--- VRAM  N/A"
    };
    const std::array<COLORREF, 4> colors { kRefGreen, RGB(72,177,59), RGB(48,128,41), RGB(34,91,30) };
    for (int i = 0; i < 4; ++i)
      RefText(dc, c, 890, 376 + i * 28, 157, 22, legend[i], ctx.fonts.smallText, colors[i]);
  }

  static void RefDrawProcesses(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    const RECT panel = R(c, 278, 546, 528, 208);
    RefPanel(dc, c, 278, 546, 528, 208);
    RefText(dc, c, 291, 552, 500, 25, L"TOP PROCESSES", RefHeadingFont(ctx), kRefGreen);
    const std::array<const wchar_t*, 6> headings { L"PID", L"PROCESS", L"CPU%", L"RAM", L"GPU%", L"STATUS" };
    const std::array<int, 6> headX { 298, 365, 516, 584, 665, 722 };
    const std::array<int, 6> headW { 55, 145, 58, 74, 46, 72 };
    for (int col = 0; col < 6; ++col)
      RefText(dc, c, headX[col], 579, headW[col], 22, headings[col], ctx.fonts.smallText, kRefDim);
    Line(dc, panel.left + S(c, 14), panel.top + S(c, 59), panel.right - S(c, 12), panel.top + S(c, 59), kRefLine, S(c, 2), PS_SOLID);
    std::vector<ProcessInfo> processes = SnapshotOrDefault(ctx).processes;
    if (!ctx.visualReferenceMode) {
      std::sort(processes.begin(), processes.end(), [](const ProcessInfo& a, const ProcessInfo& b) {
        return (a.cpuPct + a.gpuPct) > (b.cpuPct + b.gpuPct);
      });
    }
    const std::array<int, 6> colX { 298, 365, 516, 584, 665, 722 };
    const std::array<int, 6> colW { 55, 145, 58, 74, 46, 72 };
    const int first = std::clamp(ctx.taskScroll, 0, (std::max)(0, static_cast<int>(processes.size()) - 5));
    for (int i = first; i < first + 5 && i < static_cast<int>(processes.size()); ++i) {
      const ProcessInfo& p = processes[static_cast<std::size_t>(i)];
      const int visibleRow = i - first;
      const int y = 604 + visibleRow * 23;
      if (visibleRow % 2 == 0) Fill(dc, R(c, 290, y, 503, 22), RGB(1, 13, 3));
      const std::array<std::wstring, 6> cells {
        std::to_wstring(p.pid), ShortText(p.name, 18), Fixed(p.cpuPct, 1),
        p.ramBytes >= 1024ull * 1024ull * 1024ull
          ? Fixed(static_cast<double>(p.ramBytes) / (1024.0 * 1024.0 * 1024.0), 1) + L" GB"
          : std::to_wstring(p.ramBytes / (1024ull * 1024ull)) + L" MB",
        Fixed(p.gpuPct, 0), p.status.empty() ? L"UNKNOWN" : ShortText(p.status, 8)
      };
      for (int col = 0; col < 6; ++col) {
        COLORREF color = col == 5 ? kRefGreen : kRefBright;
        if (col == 2 && p.cpuPct >= 85.0) color = kRefBright;
        RefText(dc, c, colX[col], y, colW[col], 21, cells[col], ctx.fonts.smallText, color,
          col == 2 || col == 4 ? DT_RIGHT : DT_LEFT);
      }
    }
    if (processes.empty())
      RefText(dc, c, 300, 625, 475, 28, L"WAITING FOR PROCESS DATA", ctx.fonts.smallText, kRefDim, DT_CENTER);
    RefText(dc, c, 610, 727, 181, 21, L"VIEW ALL (ENTER)", ctx.fonts.smallText,
      ctx.dashboardActionFocus == 2 ? kRefBright : kRefGreen, DT_RIGHT);
  }

  static void RefDrawFrameTime(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    RefPanel(dc, c, 816, 546, 245, 128);
    RefText(dc, c, 827, 552, 220, 22, L"GPU FRAME TIME", RefHeadingFont(ctx), kRefGreen);
    const double frame = ctx.gpuFrameTimeValid ? ctx.gpuFrameTimeMs : 0.0;
    const COLORREF metricColor = frame > 16.0 ? kRefBright : kRefGreen;
    RefText(dc, c, 827, 572, 215, 38, ctx.gpuFrameTimeValid ? Fixed(frame, 2) + L" ms" : L"N/A",
      ctx.fonts.title, metricColor);
    if (!ctx.gpuFrameTimeValid)
      RefText(dc, c, 827, 597, 215, 18, L"HARDWARE DATA UNAVAILABLE", RefAxisFont(ctx.fonts.smallText), kRefDim);
    RefText(dc, c, 827, 608, 30, 16, L"16ms", RefAxisFont(ctx.fonts.smallText), kRefDim);
    RefText(dc, c, 827, 631, 30, 16, L"8ms", RefAxisFont(ctx.fonts.smallText), kRefDim);
    RefText(dc, c, 827, 652, 30, 16, L"0ms", RefAxisFont(ctx.fonts.smallText), kRefDim);
    const RECT graph = R(c, 860, 609, 187, 58);
    Fill(dc, graph, RGB(0, 7, 1));
    Outline(dc, graph, kRefInnerLine, 1, PS_DOT);
    Line(dc, graph.left, graph.top + (graph.bottom - graph.top) / 2, graph.right,
      graph.top + (graph.bottom - graph.top) / 2, kRefGrid, 1, PS_DOT);
    if (ctx.gpuFrameTimeValid)
      DrawHistoryLine(dc, graph, ctx.gpuFrameTimeHistory, 16.0, kRefGreen);
  }

  static void RefDrawMemory(HDC dc, const Canvas& c, const Snapshot& s,
                            const CoreMonitorThemeContext& ctx) {
    RefPanel(dc, c, 816, 680, 245, 74);
    const bool valid = s.ramSampleValid && s.ramTotalBytes > 0;
    const double used = valid ? BytesToGb(s.ramUsedBytes) : 0.0;
    const double total = valid ? BytesToGb(s.ramTotalBytes) : 0.0;
    const double pct = total > 0.0 ? used * 100.0 / total : 0.0;
    RefText(dc, c, 828, 685, 218, 22, L"MEMORY USAGE", RefHeadingFont(ctx), kRefGreen);
    RefText(dc, c, 828, 706, 158, 20,
      valid ? Fixed(used, 1) + L" GB / " + Fixed(total, 0) + L" GB" : L"N/A",
      ctx.fonts.smallText, kRefGreen);
    RefText(dc, c, 988, 706, 58, 20, valid ? Fixed(pct, 1) + L"%" : L"N/A",
      ctx.fonts.smallText, kRefGreen, DT_RIGHT);
    RefBar(dc, c, 830, 730, 215, 14, pct, 26);
  }
