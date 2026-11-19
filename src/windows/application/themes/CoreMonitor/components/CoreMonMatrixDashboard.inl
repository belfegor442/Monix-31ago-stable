#pragma once

  static Canvas MakeMatrixCanvas(const RECT& clientRect, int themeMode = kCoreMonitorThemeMode) {
    Canvas canvas;
    canvas.rect = clientRect;
    const LONG width = (std::max)(static_cast<LONG>(1), clientRect.right - clientRect.left);
    const LONG height = (std::max)(static_cast<LONG>(1), clientRect.bottom - clientRect.top);
    canvas.scaleX = width / 1536.0;
    canvas.scaleY = height / 864.0;
    canvas.dpiFactor = (std::max)(1.0, static_cast<double>(CoreMonitorTheme::CurrentDpiScale()) / 96.0);
    canvas.scale = (std::min)(canvas.scaleX, canvas.scaleY);
    canvas.pal = &GetPalette(themeMode);
    return canvas;
  }

  static RECT MatrixRect(const Canvas& c, int x, int y, int w, int h) {
    return R(c, x, y, w, h);
  }

  static void MatrixText(HDC dc, const RECT& rect, const std::wstring& value,
                         HFONT font, COLORREF color, UINT align = DT_LEFT) {
    Text(dc, rect, value, font, color,
      align | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
  }

  static void MatrixPanel(HDC dc, const Canvas& c, int x, int y, int w, int h,
                          const wchar_t* title, const CoreMonitorThemeContext& ctx,
                          int pageIndex) {
    const RECT panel = R(c, x, y, w, h);
    const bool hovered = ctx.hoveredMenuIndex == pageIndex;
    Fill(dc, panel, RGB(0, 5, 1));
    Outline(dc, panel, hovered ? RGB(112, 255, 132) : RGB(28, 156, 70), S(c, 1));
    if (hovered) Fill(dc, R(c, x + 1, y + 1, w - 2, 2), RGB(38, 235, 92));
    MatrixText(dc, R(c, x + 8, y + 4, w - 16, 27), title,
      ctx.fonts.body, hovered ? RGB(165, 255, 176) : RGB(112, 255, 132));
    Line(dc, X(c, x + 5), Y(c, y + 31), X(c, x + w - 5), Y(c, y + 31),
      RGB(13, 92, 38), 1);
  }

  static std::wstring MatrixDateText() {
    SYSTEMTIME now {};
    GetLocalTime(&now);
    wchar_t value[24] {};
    swprintf_s(value, L"%02u/%02u/%04u",
      static_cast<unsigned>(now.wDay), static_cast<unsigned>(now.wMonth),
      static_cast<unsigned>(now.wYear));
    return value;
  }

  static void DrawMatrixLogo(HDC dc, const Canvas& c) {
    static constexpr const wchar_t* kRows[] = {
      L"1100011", L"1110111", L"1011111", L"1010111",
      L"1010011", L"1010011", L"1010011"
    };
    constexpr int cell = 10;
    constexpr int gap = 2;
    const int originX = 30;
    const int originY = 102;
    for (int row = 0; row < 7; ++row) {
      for (int column = 0; column < 7; ++column) {
        if (kRows[row][column] == L'1') {
          Fill(dc, R(c, originX + column * (cell + gap),
            originY + row * (cell + gap), cell, cell), RGB(255, 54, 48));
        }
      }
    }
  }

  static std::wstring MatrixPercent(bool valid, double value) {
    return valid ? Fixed(std::clamp(value, 0.0, 100.0), 0) + L"%" : L"N/A";
  }

  static void MatrixBar(HDC dc, const Canvas& c, int x, int y, int w, double pct) {
    const RECT bar = R(c, x, y, w, 14);
    Fill(dc, bar, RGB(0, 13, 3));
    Outline(dc, bar, RGB(12, 78, 31));
    const int filled = static_cast<int>((w - 2) * std::clamp(pct, 0.0, 100.0) / 100.0);
    if (filled > 0) Fill(dc, R(c, x + 1, y + 1, filled, 12),
      pct >= 90.0 ? RGB(255, 64, 56) : RGB(38, 235, 92));
  }

  static void MatrixGraph(HDC dc, const Canvas& c, const RECT& plot,
                          const std::vector<double>* history, double maximum,
                          const std::wstring& current, const CoreMonitorThemeContext& ctx,
                          COLORREF color, bool valid) {
    Fill(dc, plot, RGB(0, 7, 2));
    Outline(dc, plot, RGB(9, 61, 26));
    for (int i = 1; i < 4; ++i) {
      const int yy = plot.top + (plot.bottom - plot.top) * i / 4;
      Line(dc, plot.left + 1, yy, plot.right - 1, yy, RGB(8, 35, 17), 1);
    }
    for (int i = 1; i < 8; ++i) {
      const int xx = plot.left + (plot.right - plot.left) * i / 8;
      Line(dc, xx, plot.top + 1, xx, plot.bottom - 1, RGB(8, 35, 17), 1);
    }
    if (valid && history && history->size() >= 2) {
      DrawHistoryLine(dc, plot, history, maximum, color);
    } else if (!valid) {
      MatrixText(dc, plot, L"DATA UNAVAILABLE", ctx.fonts.smallText, RGB(70, 125, 78), DT_CENTER);
    } else {
      MatrixText(dc, plot, L"COLLECTING SAMPLES", ctx.fonts.smallText, RGB(70, 125, 78), DT_CENTER);
    }
    MatrixText(dc, R(c, static_cast<int>((plot.left - c.rect.left) / c.scaleX),
      static_cast<int>((plot.top - c.rect.top) / c.scaleY) - 18,
      static_cast<int>((plot.right - plot.left) / c.scaleX), 17),
      current, ctx.fonts.smallText, color, DT_RIGHT);
  }

  static void DrawMatrixHeader(HDC dc, const Canvas& c,
                               const CoreMonitorThemeContext& ctx) {
    Fill(dc, R(c, 0, 0, 1536, 48), RGB(0, 5, 1));
    Line(dc, X(c, 8), Y(c, 5), X(c, 1528), Y(c, 5), RGB(24, 135, 60), 1);
    Line(dc, X(c, 8), Y(c, 45), X(c, 1528), Y(c, 45), RGB(24, 135, 60), 1);
    MatrixText(dc, R(c, 18, 5, 42, 36), L"M", ctx.fonts.title,
      RGB(255, 54, 48), DT_CENTER);
    MatrixText(dc, R(c, 77, 7, 850, 34),
      L"MONIX v1.0 - Monitorización y Diagnóstico del Sistema",
      ctx.fonts.body, RGB(255, 72, 64));
    MatrixText(dc, R(c, 972, 7, 444, 32),
      OperatingSystemText() + L"  |  " + ClockText() + L"  " + MatrixDateText(),
      ctx.fonts.smallText, RGB(74, 218, 92), DT_RIGHT);
    const auto windowButton = [&](int x, int width, int kind) {
      const RECT button = R(c, x, 7, width, 34);
      Outline(dc, button, RGB(20, 102, 48));
      if (kind == 0) {
        Line(dc, X(c, x + 9), Y(c, 29), X(c, x + width - 9), Y(c, 29), RGB(75, 245, 104), 2);
      } else if (kind == 1) {
        Outline(dc, R(c, x + 9, 15, width - 18, 17), RGB(75, 245, 104));
      } else {
        Line(dc, X(c, x + 8), Y(c, 14), X(c, x + width - 8), Y(c, 34), RGB(255, 72, 64), 2);
        Line(dc, X(c, x + width - 8), Y(c, 14), X(c, x + 8), Y(c, 34), RGB(255, 72, 64), 2);
      }
    };
    windowButton(1438, 28, 0);
    windowButton(1468, 28, 1);
    windowButton(1498, 28, 2);
    Line(dc, X(c, 67), Y(c, 7), X(c, 67), Y(c, 42), RGB(24, 135, 60), 1);
  }

  static void DrawMatrixOverview(HDC dc, const Canvas& c,
                                 const CoreMonitorThemeContext& ctx,
                                 const Snapshot& s) {
    MatrixPanel(dc, c, 8, 54, 372, 410, L"01. SYSTEM / OVERVIEW", ctx, 0);
    DrawMatrixLogo(dc, c);
    MatrixText(dc, R(c, 150, 96, 210, 38), L"MONIX", ctx.fonts.title, RGB(104, 255, 124));
    MatrixText(dc, R(c, 152, 132, 208, 30),
      s.cpuSampleValid || s.ramSampleValid ? L"Sistema operativo." : L"Esperando telemetría.",
      ctx.fonts.smallText, RGB(68, 190, 82));

    const double cpu = s.cpuSampleValid ? s.cpuPct : 0.0;
    const double ram = s.ramSampleValid && s.ramTotalBytes
      ? BytesToGb(s.ramUsedBytes) * 100.0 / BytesToGb(s.ramTotalBytes) : 0.0;
    const double gpu = s.gpuPctValid == 1 ? s.gpuPct : 0.0;
    const double disk = s.diskSampleValid ? s.diskPctUsed : 0.0;
    struct Metric { const wchar_t* label; bool valid; double pct; int y; };
    const Metric metrics[] = {
      { L"CPU:", s.cpuSampleValid, cpu, 190 },
      { L"RAM:", s.ramSampleValid && s.ramTotalBytes > 0, ram, 233 },
      { L"GPU:", s.gpuPctValid == 1, gpu, 276 },
      { L"Disco C:", s.diskSampleValid, disk, 319 }
    };
    for (const auto& metric : metrics) {
      MatrixText(dc, R(c, 20, metric.y, 112, 24), metric.label, ctx.fonts.body, RGB(88, 232, 100));
      MatrixText(dc, R(c, 136, metric.y, 48, 24), MatrixPercent(metric.valid, metric.pct),
        ctx.fonts.body, RGB(88, 245, 102), DT_RIGHT);
      if (metric.valid) MatrixBar(dc, c, 196, metric.y + 5, 160, metric.pct);
      else MatrixText(dc, R(c, 198, metric.y, 150, 24), L"NO DISPONIBLE",
        ctx.fonts.smallText, RGB(94, 135, 98));
    }
    Line(dc, X(c, 18), Y(c, 354), X(c, 368), Y(c, 354), RGB(12, 78, 31), 1);
    MatrixText(dc, R(c, 20, 360, 335, 27),
      L"Uptime: " + Hms(s.uptimeSeconds), ctx.fonts.body, RGB(86, 225, 99));
    Line(dc, X(c, 18), Y(c, 391), X(c, 368), Y(c, 391), RGB(12, 78, 31), 1);
    const bool healthOk = s.cpuSampleValid && s.ramSampleValid &&
      s.cpuPct < 90.0 && ram < 90.0 &&
      (!s.diskSampleValid || s.diskPctUsed < 95.0) && !s.cpuThrottling;
    MatrixText(dc, R(c, 20, 397, 335, 25),
      healthOk ? L"Estado general:  TODO EN ORDEN" : L"Estado general:  REVISAR",
      ctx.fonts.smallText, healthOk ? RGB(92, 255, 105) : RGB(255, 88, 62));
    MatrixText(dc, R(c, 20, 433, 344, 22),
      L"Procesos: " + std::to_wstring(s.processCount) +
      L"   Hilos: " + std::to_wstring(s.threadCount),
      ctx.fonts.smallText, RGB(65, 182, 78));
  }

  static void DrawMatrixHardware(HDC dc, const Canvas& c,
                                 const CoreMonitorThemeContext& ctx,
                                 const Snapshot& s) {
    MatrixPanel(dc, c, 390, 54, 338, 410, L"02. HARDWARE", ctx, 1);
    const auto row = [&](int y, const wchar_t* label, const std::wstring& a,
                         const std::wstring& b) {
      MatrixText(dc, R(c, 400, y, 86, 23), label, ctx.fonts.smallText, RGB(83, 238, 98));
      MatrixText(dc, R(c, 492, y, 226, 23), a, ctx.fonts.smallText, RGB(190, 213, 192));
      MatrixText(dc, R(c, 492, y + 23, 226, 23), b, ctx.fonts.smallText, RGB(190, 213, 192));
    };
    std::wstring cpuName = s.cpuBrand[0] ? Utf8ToWide(s.cpuBrand) : L"N/A";
    for (const wchar_t* marker : { L" 6-Core", L" 8-Core", L" 12-Core",
                                   L" Processor", L" with Radeon" }) {
      const auto position = cpuName.find(marker);
      if (position != std::wstring::npos) {
        cpuName.resize(position);
        break;
      }
    }
    const std::wstring amdPrefix = L"AMD ";
    if (cpuName.rfind(amdPrefix, 0) == 0) cpuName.erase(0, amdPrefix.size());
    row(95, L"CPU:", cpuName,
      s.cpuCores > 0 ? std::to_wstring(s.cpuCores) + L" Cores / " +
        std::to_wstring(s.cpuLogicalCpus) + L" Threads" : L"Topology N/A");
    MatrixText(dc, R(c, 492, 142, 226, 22),
      s.estimatedFrequencyMhz > 0 ? Fixed(s.estimatedFrequencyMhz / 1000.0, 2) + L" GHz" : L"Clock N/A",
      ctx.fonts.smallText, RGB(190, 213, 192));
    Line(dc, X(c, 400), Y(c, 170), X(c, 718), Y(c, 170), RGB(12, 78, 31), 1);
    std::wstring gpuName = s.gpuModel;
    const std::wstring vendorPrefix = L"NVIDIA GeForce ";
    if (gpuName.rfind(vendorPrefix, 0) == 0) gpuName.erase(0, vendorPrefix.size());
    row(178, L"GPU:", gpuName.empty() ? L"N/A" : gpuName,
      s.gpuVramTotalBytes ? Fixed(BytesToGb(s.gpuVramTotalBytes), 1) + L" GB VRAM" : L"VRAM N/A");
    MatrixText(dc, R(c, 492, 225, 226, 22),
      s.gpuTempC > 0 ? L"Temp: " + Fixed(s.gpuTempC, 0) + L" C" : L"Temp: N/A",
      ctx.fonts.smallText, RGB(190, 213, 192));
    Line(dc, X(c, 400), Y(c, 251), X(c, 718), Y(c, 251), RGB(12, 78, 31), 1);
    row(259, L"RAM:", s.ramTotalBytes ? Fixed(BytesToGb(s.ramTotalBytes), 1) + L" GB RAM" : L"N/A",
      s.ramTotalBytes ? L"Uso: " + Fixed(BytesToGb(s.ramUsedBytes), 1) + L" GB" : L"Uso N/A");
    Line(dc, X(c, 400), Y(c, 312), X(c, 718), Y(c, 312), RGB(12, 78, 31), 1);
    row(320, L"Discos:",
      s.diskSampleValid ? L"C: " + MatrixPercent(true, s.diskPctUsed) + L" usado" : L"C: N/A",
      s.diskTotalBytes ? Fixed(BytesToGb(s.diskTotalBytes), 0) + L" GB / " +
        FormatBytes(s.diskFreeBytes) + L" libres" : L"Capacidad N/A");
    Line(dc, X(c, 400), Y(c, 373), X(c, 718), Y(c, 373), RGB(12, 78, 31), 1);
    MatrixText(dc, R(c, 400, 380, 318, 23),
      L"Sensores  CPU " + (s.cpuCoreTempC > 0 ? Fixed(s.cpuCoreTempC, 0) + L" C" : L"N/A") +
      L"   GPU " + (s.gpuTempC > 0 ? Fixed(s.gpuTempC, 0) + L" C" : L"N/A"),
      ctx.fonts.smallText, RGB(86, 225, 99));
    MatrixText(dc, R(c, 400, 409, 318, 22),
      L"Placa " + (s.motherboardTempC > 0 ? Fixed(s.motherboardTempC, 0) + L" C" : L"N/A") +
      L"   VRM " + (s.vrmTempC > 0 ? Fixed(s.vrmTempC, 0) + L" C" : L"N/A"),
      ctx.fonts.smallText, RGB(86, 225, 99));
  }

  static void DrawMatrixProcesses(HDC dc, const Canvas& c,
                                  const CoreMonitorThemeContext& ctx,
                                  const Snapshot& s) {
    MatrixPanel(dc, c, 735, 54, 410, 410, L"03. PROCESSES", ctx, 2);
    const RECT header = R(c, 742, 92, 396, 25);
    Fill(dc, header, RGB(0, 16, 4));
    MatrixText(dc, R(c, 744, 92, 56, 24), L"PID", ctx.fonts.smallText, RGB(172, 208, 176));
    MatrixText(dc, R(c, 802, 92, 140, 24), L"Proceso", ctx.fonts.smallText, RGB(172, 208, 176));
    MatrixText(dc, R(c, 944, 92, 44, 24), L"CPU%", ctx.fonts.smallText, RGB(172, 208, 176));
    MatrixText(dc, R(c, 990, 92, 70, 24), L"RAM", ctx.fonts.smallText, RGB(172, 208, 176));
    MatrixText(dc, R(c, 1062, 92, 76, 24), L"Estado", ctx.fonts.smallText, RGB(172, 208, 176));
    std::vector<ProcessInfo> processes = s.processes;
    std::sort(processes.begin(), processes.end(), [](const ProcessInfo& a, const ProcessInfo& b) {
      return a.cpuPct > b.cpuPct;
    });
    const int rows = 7;
    const ProcessInfo* selected = nullptr;
    for (int i = 0; i < rows && i < static_cast<int>(processes.size()); ++i) {
      const auto& p = processes[static_cast<std::size_t>(i)];
      const int y = 119 + i * 27;
      if (p.pid == ctx.selectedTaskPid) selected = &p;
      Fill(dc, R(c, 742, y, 396, 25), i == 0 ? RGB(0, 42, 12) : (i % 2 ? RGB(0, 11, 2) : RGB(0, 7, 1)));
      MatrixText(dc, R(c, 744, y, 56, 24), std::to_wstring(p.pid), ctx.fonts.smallText, RGB(194, 218, 195));
      MatrixText(dc, R(c, 802, y, 140, 24), ShortText(p.name, 18), ctx.fonts.smallText, RGB(194, 218, 195));
      MatrixText(dc, R(c, 944, y, 44, 24), Fixed(p.cpuPct, 1), ctx.fonts.smallText, RGB(95, 239, 105), DT_RIGHT);
      MatrixText(dc, R(c, 990, y, 70, 24), FormatBytes(p.ramBytes), ctx.fonts.smallText, RGB(194, 218, 195), DT_RIGHT);
      MatrixText(dc, R(c, 1062, y, 76, 24), p.status.empty() ? L"Activo" : ShortText(p.status, 10),
        ctx.fonts.smallText, RGB(95, 239, 105));
    }
    if (!selected && !processes.empty()) selected = &processes.front();
    if (processes.empty()) {
      MatrixText(dc, R(c, 744, 130, 392, 38),
        s.processSampleValid ? L"No hay procesos disponibles." : L"Esperando captura de procesos...",
        ctx.fonts.smallText, RGB(90, 135, 94), DT_CENTER);
    }
    Line(dc, X(c, 742), Y(c, 314), X(c, 1138), Y(c, 314), RGB(13, 92, 38), 1);
    MatrixText(dc, R(c, 744, 320, 390, 23), L"Detalles del proceso:", ctx.fonts.body, RGB(91, 242, 102));
    if (selected) {
      MatrixText(dc, R(c, 744, 346, 392, 22), selected->name, ctx.fonts.smallText, RGB(255, 220, 92));
      MatrixText(dc, R(c, 744, 370, 180, 22), L"PID: " + std::to_wstring(selected->pid),
        ctx.fonts.smallText, RGB(190, 213, 192));
      MatrixText(dc, R(c, 932, 370, 205, 22), L"Prioridad: " +
        (selected->priority.empty() ? L"N/A" : selected->priority),
        ctx.fonts.smallText, RGB(190, 213, 192));
      MatrixText(dc, R(c, 744, 394, 180, 22), L"Memoria: " + FormatBytes(selected->ramBytes),
        ctx.fonts.smallText, RGB(190, 213, 192));
      MatrixText(dc, R(c, 932, 394, 205, 22), L"CPU: " + Fixed(selected->cpuPct, 1) + L"%",
        ctx.fonts.smallText, RGB(190, 213, 192));
      MatrixText(dc, R(c, 744, 420, 392, 25),
        L"Descripción: " + ShortText(selected->name, 36),
        ctx.fonts.smallText, RGB(190, 213, 192));
    } else {
      MatrixText(dc, R(c, 744, 354, 390, 28), L"Selecciona PROCESSES para ver el administrador.",
        ctx.fonts.smallText, RGB(90, 135, 94));
    }
  }

  static const std::vector<double>& MatrixDiskHistory(const Snapshot& s) {
    static thread_local std::vector<double> history;
    static thread_local ULONGLONG lastSampleMs = 0;
    const ULONGLONG now = GetTickCount64();
    if (s.diskSampleValid && (lastSampleMs == 0 || now - lastSampleMs >= 1000)) {
      const double readWriteMBps =
        static_cast<double>(s.diskReadBytesPerSec + s.diskWriteBytesPerSec) / 1000000.0;
      history.push_back(readWriteMBps);
      if (history.size() > 120) history.erase(history.begin());
      lastSampleMs = now;
    }
    return history;
  }

  static const std::vector<double>& MatrixRamHistory(const Snapshot& s) {
    static thread_local std::vector<double> history;
    static thread_local ULONGLONG lastSampleMs = 0;
    const ULONGLONG now = GetTickCount64();
    if (s.ramSampleValid && s.ramTotalBytes > 0 &&
        (lastSampleMs == 0 || now - lastSampleMs >= 1000)) {
      history.push_back(BytesToGb(s.ramUsedBytes));
      if (history.size() > 120) history.erase(history.begin());
      lastSampleMs = now;
    }
    return history;
  }

  static std::wstring MatrixLogTime(const LogEntry& entry) {
    const std::wstring& value = entry.fullTimestamp.empty() ? entry.time : entry.fullTimestamp;
    const auto separator = value.find_last_of(L"T ");
    if (separator != std::wstring::npos && separator + 1 < value.size()) {
      const std::wstring tail = value.substr(separator + 1);
      return tail.size() >= 8 ? tail.substr(0, 8) : tail;
    }
    return value.size() >= 8 ? value.substr(value.size() - 8) : L"N/A";
  }

  static std::wstring MatrixEventChannelLabel(const std::wstring& channel) {
    if (channel == L"Application") return L"APP";
    if (channel == L"System") return L"SYS";
    if (channel == L"Security") return L"SEC";
    if (channel == L"Setup") return L"SETUP";
    return ShortText(channel.empty() ? L"N/A" : channel, 13);
  }

  static std::wstring MatrixLanAddress(const Snapshot& snapshot) {
    if (!snapshot.netPrimaryIpv4Address.empty()) return snapshot.netPrimaryIpv4Address;
    for (const auto& address : snapshot.netAdapterAddresses) {
      if (address.rfind(L"10.", 0) == 0 || address.rfind(L"192.168.", 0) == 0) return address;
      if (address.rfind(L"172.", 0) == 0) {
        const auto secondDot = address.find(L'.', 4);
        if (secondDot != std::wstring::npos) {
          try {
            const int secondOctet = std::stoi(address.substr(4, secondDot - 4));
            if (secondOctet >= 16 && secondOctet <= 31) return address;
          } catch (...) {
          }
        }
      }
    }
    return snapshot.netAdapterAddresses.empty() ? L"N/A" : *snapshot.netAdapterAddresses.begin();
  }

  static void DrawMatrixPerformance(HDC dc, const Canvas& c,
                                    const CoreMonitorThemeContext& ctx,
                                    const Snapshot& s) {
    MatrixPanel(dc, c, 1153, 54, 375, 410, L"04. PERFORMANCE", ctx, 3);
    const auto& diskHistory = MatrixDiskHistory(s);
    const auto& ramHistory = MatrixRamHistory(s);
    const int x = 1163;
    const int right = 1518;
    struct GraphRow { const wchar_t* name; const std::vector<double>* history; double maximum; double value; bool valid; };
    const bool ramValid = s.ramSampleValid && s.ramTotalBytes > 0;
    const double ramTotalGb = ramValid ? BytesToGb(s.ramTotalBytes) : 0.0;
    const double ramUsedGb = ramValid ? BytesToGb(s.ramUsedBytes) : 0.0;
    const GraphRow rows[] = {
      { L"CPU (%)", ctx.cpuHistory, 100.0, s.cpuPct, s.cpuSampleValid },
      { L"Memoria (GB)", &ramHistory, ramTotalGb, ramUsedGb, ramValid },
      { L"Disco (MB/s)", &diskHistory, 100.0,
        static_cast<double>(s.diskReadBytesPerSec + s.diskWriteBytesPerSec) / 1000000.0, s.diskSampleValid },
      { L"Red (Mbps)", ctx.netHistory, 100.0,
        static_cast<double>(s.netDownBytesPerSec + s.netUpBytesPerSec) * 8.0 / 1000000.0, s.networkSampleValid }
    };
    for (int i = 0; i < 4; ++i) {
      const int top = 94 + i * 88;
      MatrixText(dc, R(c, x, top, 145, 20), rows[i].name, ctx.fonts.smallText, RGB(85, 238, 100));
      const std::wstring current = i == 0 ? L"Actual: " + MatrixPercent(rows[i].valid, rows[i].value) :
        i == 1 ? L"Actual: " + Fixed(rows[i].value, 1) + L" / " +
          Fixed(rows[i].maximum, 1) + L" GB" :
        i == 2 ? L"R " + RateText(s.diskReadBytesPerSec) + L"  W " + RateText(s.diskWriteBytesPerSec) :
        L"DN " + Fixed(s.netDownBytesPerSec * 8.0 / 1000000.0, 1) +
          L"  UP " + Fixed(s.netUpBytesPerSec * 8.0 / 1000000.0, 1);
      MatrixText(dc, R(c, x + 125, top, right - x - 125, 20), current,
        ctx.fonts.smallText, RGB(85, 238, 100), DT_RIGHT);
      RECT plot = R(c, x, top + 22, right - x, 60);
      MatrixGraph(dc, c, plot, rows[i].history, rows[i].maximum,
        L"", ctx, i == 3 ? RGB(66, 215, 224) : RGB(38, 240, 93), rows[i].valid);
      if (i == 2 && rows[i].valid) {
        const double scale = std::clamp(rows[i].value / 100.0, 0.0, 1.0);
        MatrixBar(dc, c, x + 4, top + 67, right - x - 8, scale * 100.0);
      }
    }
  }

  static void DrawMatrixLog(HDC dc, const Canvas& c,
                            const CoreMonitorThemeContext& ctx) {
    MatrixPanel(dc, c, 8, 470, 372, 376, L"05. LOG", ctx, 4);
    struct LogButton { int left; int width; const wchar_t* label; bool active; };
    const LogButton buttons[] = {
      { 18, 66, L"BUSCAR", false },
      { 88, 66, L"FILTRO", false },
      { 158, 60, ctx.livePaused ? L"SIGUE" : L"PAUSA", ctx.livePaused },
      { 222, 66, L"BORRAR", false },
      { 292, 74, L"EXPORT", false }
    };
    for (const auto& button : buttons) {
      const RECT rect = R(c, button.left, 505, button.width, 25);
      Fill(dc, rect, button.active ? RGB(0, 42, 12) : RGB(0, 11, 2));
      Outline(dc, rect, button.active ? RGB(65, 218, 86) : RGB(18, 100, 43));
      MatrixText(dc, R(c, button.left + 2, 506, button.width - 4, 22),
        button.label, ctx.fonts.smallText,
        button.active ? RGB(112, 255, 132) : RGB(100, 235, 108), DT_CENTER);
    }
    Line(dc, X(c, 16), Y(c, 533), X(c, 372), Y(c, 533), RGB(12, 78, 31), 1);
    const auto entries = FilteredLogEntries(ctx);
    const int count = (std::min)(10, static_cast<int>(entries.size()));
    for (int i = 0; i < count; ++i) {
      const LogEntry& e = *entries[entries.size() - 1 - static_cast<std::size_t>(i)];
      const int y = 539 + i * 25;
      MatrixText(dc, R(c, 18, y, 92, 22), MatrixLogTime(e), ctx.fonts.smallText, RGB(161, 190, 164));
      MatrixText(dc, R(c, 112, y, 80, 22), ShortText(e.domain.empty() ? e.module : e.domain, 9),
        ctx.fonts.smallText, RGB(90, 220, 103));
      MatrixText(dc, R(c, 194, y, 70, 22), ShortText(e.severity, 8),
        ctx.fonts.smallText, LogSeverityColor(e.severity));
      MatrixText(dc, R(c, 266, y, 104, 22), e.message, ctx.fonts.smallText,
        RGB(178, 202, 180));
    }
    if (entries.empty()) {
      MatrixText(dc, R(c, 18, 560, 350, 40), L"No hay eventos registrados en esta sesión.",
        ctx.fonts.smallText, RGB(90, 135, 94));
    }
    Line(dc, X(c, 16), Y(c, 797), X(c, 372), Y(c, 797), RGB(12, 78, 31), 1);
    MatrixText(dc, R(c, 18, 803, 350, 25),
      L"Registros: " + std::to_wstring(entries.size()) +
      L"   Filtro: " + LogFilterName(ctx.activeFilter),
      ctx.fonts.smallText, RGB(73, 187, 85));
  }

  static void DrawMatrixWindowsEvents(HDC dc, const Canvas& c,
                                      const CoreMonitorThemeContext& ctx) {
    MatrixPanel(dc, c, 390, 470, 373, 376, L"06. WINDOWS EVENTS", ctx, 5);
    MatrixText(dc, R(c, 400, 505, 350, 22),
      L"CH: " + std::wstring(WindowsEventChannelFilterName(ctx.windowsEventChannelFilter)) +
      L"   LVL: " + WindowsEventSeverityFilterName(ctx.windowsEventSeverityFilter),
      ctx.fonts.smallText, RGB(92, 232, 105));
    Line(dc, X(c, 398), Y(c, 533), X(c, 755), Y(c, 533), RGB(12, 78, 31), 1);
    MatrixText(dc, R(c, 400, 534, 80, 20), L"Canal", ctx.fonts.smallText, RGB(172, 208, 176));
    MatrixText(dc, R(c, 482, 534, 58, 20), L"ID", ctx.fonts.smallText, RGB(172, 208, 176));
    MatrixText(dc, R(c, 542, 534, 72, 20), L"Nivel", ctx.fonts.smallText, RGB(172, 208, 176));
    MatrixText(dc, R(c, 616, 534, 133, 20), L"Fecha / hora", ctx.fonts.smallText, RGB(172, 208, 176));
    const auto entries = FilteredWindowsEventEntries(ctx);
    const int count = (std::min)(10, static_cast<int>(entries.size()));
    for (int i = 0; i < count; ++i) {
      const LogEntry& e = *entries[entries.size() - 1 - static_cast<std::size_t>(i)];
      const int y = 558 + i * 22;
      const auto eventTime = WindowsEventMetadataValue(e.metadata, L"event_time=");
      const auto channel = WindowsEventMetadataValue(e.metadata, L"channel=");
      const auto eventId = WindowsEventMetadataValue(e.metadata, L"event_id=");
      MatrixText(dc, R(c, 400, y, 80, 22), MatrixEventChannelLabel(channel),
        ctx.fonts.smallText, RGB(90, 220, 103));
      MatrixText(dc, R(c, 482, y, 58, 22), eventId.empty() ? L"N/A" : eventId,
        ctx.fonts.smallText, RGB(178, 202, 180));
      MatrixText(dc, R(c, 542, y, 72, 22), ShortText(e.severity, 8),
        ctx.fonts.smallText, LogSeverityColor(e.severity));
      const std::wstring timeLabel = eventTime.empty() ? MatrixLogTime(e) :
        (eventTime.size() >= 8 ? eventTime.substr(eventTime.size() - 8) : eventTime);
      MatrixText(dc, R(c, 616, y, 133, 22), timeLabel,
        ctx.fonts.smallText, RGB(161, 190, 164));
    }
    if (entries.empty()) {
      MatrixText(dc, R(c, 400, 560, 350, 40),
        L"No se han capturado eventos de Windows.", ctx.fonts.smallText, RGB(90, 135, 94));
    }
    Line(dc, X(c, 398), Y(c, 797), X(c, 755), Y(c, 797), RGB(12, 78, 31), 1);
    MatrixText(dc, R(c, 400, 803, 350, 25),
      L"Total filtrado: " + std::to_wstring(entries.size()),
      ctx.fonts.smallText, RGB(73, 187, 85));
  }

  static void DrawMatrixNetwork(HDC dc, const Canvas& c,
                                const CoreMonitorThemeContext& ctx,
                                const Snapshot& s) {
    MatrixPanel(dc, c, 771, 470, 374, 376, L"07. NETWORK", ctx, 6);
    const std::wstring adapterName = s.netPrimaryAdapterName.empty()
      ? L"PHYSICAL ADAPTER N/A" : ShortText(s.netPrimaryAdapterName, 24);
    MatrixText(dc, R(c, 782, 505, 350, 22),
      adapterName + L"  |  " + LinkSpeedText(s.netPrimaryLinkSpeedBps),
      ctx.fonts.smallText, RGB(92, 232, 105));
    Line(dc, X(c, 780), Y(c, 532), X(c, 1137), Y(c, 532), RGB(12, 78, 31), 1);

    MatrixText(dc, R(c, 782, 539, 155, 20), L"DOWNLOAD",
      ctx.fonts.smallText, RGB(92, 232, 105));
    MatrixText(dc, R(c, 929, 539, 202, 20),
      s.networkSampleValid ? RateText(s.netDownBytesPerSec) : L"N/A",
      ctx.fonts.smallText, RGB(188, 222, 190), DT_RIGHT);
    RECT down = R(c, 782, 561, 350, 43);
    MatrixGraph(dc, c, down, ctx.netHistory, 100.0, L"", ctx,
      RGB(60, 215, 220), s.networkSampleValid);

    MatrixText(dc, R(c, 782, 612, 155, 20), L"UPLOAD",
      ctx.fonts.smallText, RGB(92, 232, 105));
    MatrixText(dc, R(c, 929, 612, 202, 20),
      s.networkSampleValid ? RateText(s.netUpBytesPerSec) : L"N/A",
      ctx.fonts.smallText, RGB(188, 222, 190), DT_RIGHT);
    RECT up = R(c, 782, 634, 350, 43);
    MatrixGraph(dc, c, up, ctx.netUploadHistory, 100.0, L"", ctx,
      RGB(92, 232, 105), s.networkSampleValid);

    MatrixText(dc, R(c, 782, 688, 170, 22), L"LATENCY",
      ctx.fonts.smallText, RGB(92, 232, 105));
    MatrixText(dc, R(c, 952, 688, 180, 22),
      s.latencyMs < 0 ? L"N/A" : (s.latencyMs == 0 ? L"<1 ms" : std::to_wstring(s.latencyMs) + L" ms"),
      ctx.fonts.smallText, RGB(188, 222, 190), DT_RIGHT);
    MatrixText(dc, R(c, 782, 713, 170, 22), L"CONNECTIONS",
      ctx.fonts.smallText, RGB(92, 232, 105));
    MatrixText(dc, R(c, 952, 713, 180, 22),
      std::to_wstring(s.inboundConnections + s.outboundConnections),
      ctx.fonts.smallText, RGB(188, 222, 190), DT_RIGHT);
    MatrixText(dc, R(c, 782, 742, 350, 20),
      L"LAN IP: " + MatrixLanAddress(s),
      ctx.fonts.smallText, RGB(88, 205, 102));
    MatrixText(dc, R(c, 782, 766, 350, 20),
      L"GW: " + (s.netPrimaryIpv4Gateway.empty() ? L"N/A" : s.netPrimaryIpv4Gateway),
      ctx.fonts.smallText, RGB(88, 205, 102));
    MatrixText(dc, R(c, 782, 790, 350, 20),
      L"DNS: " + (s.netPrimaryDnsServers.empty() ? L"N/A" : ShortText(s.netPrimaryDnsServers, 44)),
      ctx.fonts.smallText, RGB(88, 205, 102));
  }

  static void DrawMatrixSettings(HDC dc, const Canvas& c,
                                 const CoreMonitorThemeContext& ctx) {
    MatrixPanel(dc, c, 1153, 470, 375, 376, L"08. SETTINGS", ctx, 7);
    MatrixText(dc, R(c, 1164, 505, 350, 24),
      L"CONTROLES RÁPIDOS",
      ctx.fonts.smallText, RGB(97, 228, 108));
    Line(dc, X(c, 1161), Y(c, 535), X(c, 1519), Y(c, 535), RGB(12, 78, 31), 1);
    const auto setting = [&](int y, const wchar_t* name, bool enabled) {
      Fill(dc, R(c, 1165, y + 3, 13, 13), enabled ? RGB(38, 220, 78) : RGB(0, 10, 2));
      Outline(dc, R(c, 1165, y + 3, 13, 13), RGB(40, 160, 67));
      MatrixText(dc, R(c, 1187, y, 220, 21), name, ctx.fonts.smallText, RGB(180, 211, 183));
      MatrixText(dc, R(c, 1407, y, 103, 21), enabled ? L"ON" : L"OFF",
        ctx.fonts.smallText, enabled ? RGB(75, 235, 95) : RGB(118, 145, 120), DT_RIGHT);
    };
    setting(547, L"NOTIFICATIONS", ctx.config.notificationsEnabled);
    setting(579, L"ALERT SOUND", ctx.config.soundEnabled);
    setting(611, L"PAUSE LOGS", ctx.config.pauseLiveLogs);
    setting(643, L"VSYNC", ctx.config.vSyncEnabled);
    setting(675, L"FPS COUNTER", ctx.config.showFps);
    setting(707, L"CRT EFFECTS", ctx.config.crtEnabled);
    Line(dc, X(c, 1161), Y(c, 743), X(c, 1519), Y(c, 743), RGB(12, 78, 31), 1);
    MatrixText(dc, R(c, 1164, 750, 350, 24),
      L"Intervalo: " + std::to_wstring(ctx.config.telemetryIntervalMs) +
      L" ms   Historial: " + std::to_wstring(ctx.config.historyCapacity),
      ctx.fonts.smallText, RGB(88, 205, 102));
    MatrixText(dc, R(c, 1164, 812, 350, 22), L"ABRIR AJUSTES  >",
      ctx.fonts.body, RGB(255, 92, 76), DT_CENTER);
  }

  static void DrawMatrixDashboard(HDC dc, const RECT& clientRect,
                                  const CoreMonitorThemeContext& ctx) {
    const Canvas c = MakeMatrixCanvas(clientRect, ctx.config.themeMode);
    s_pal = c.pal;
    Fill(dc, clientRect, RGB(0, 0, 0));
    Fill(dc, c.rect, RGB(0, 2, 0));
    DrawMatrixHeader(dc, c, ctx);
    const Snapshot& s = SnapshotOrDefault(ctx);
    DrawMatrixOverview(dc, c, ctx, s);
    DrawMatrixHardware(dc, c, ctx, s);
    DrawMatrixProcesses(dc, c, ctx, s);
    DrawMatrixPerformance(dc, c, ctx, s);
    DrawMatrixLog(dc, c, ctx);
    DrawMatrixWindowsEvents(dc, c, ctx);
    DrawMatrixNetwork(dc, c, ctx, s);
    DrawMatrixSettings(dc, c, ctx);
  }

  static int HitTestMatrixTile(const RECT& clientRect, POINT point) {
    const Canvas c = MakeMatrixCanvas(clientRect, kCoreMonitorThemeMode);
    if (!PtInRect(&c.rect, point)) return -1;
    const double x = (point.x - c.rect.left) / c.scaleX;
    const double y = (point.y - c.rect.top) / c.scaleY;
    if (y < 54.0 || y >= 846.0) return -1;
    struct Tile { double left; double right; int page; };
    static constexpr Tile tiles[] = {
      { 8.0, 380.0, 0 }, { 390.0, 728.0, 1 }, { 735.0, 1145.0, 2 }, { 1153.0, 1528.0, 3 },
      { 8.0, 380.0, 4 }, { 390.0, 763.0, 5 }, { 771.0, 1145.0, 6 }, { 1153.0, 1528.0, 7 }
    };
    for (int i = 0; i < 8; ++i) {
      const double top = i < 4 ? 54.0 : 470.0;
      const double bottom = i < 4 ? 464.0 : 846.0;
      if (x >= tiles[i].left && x < tiles[i].right && y >= top && y < bottom)
        return tiles[i].page;
    }
    return -1;
  }

  static int HitTestMatrixLogAction(const RECT& clientRect, POINT point) {
    const Canvas c = MakeMatrixCanvas(clientRect, kCoreMonitorThemeMode);
    if (!PtInRect(&c.rect, point)) return -1;
    const double x = (point.x - c.rect.left) / c.scaleX;
    const double y = (point.y - c.rect.top) / c.scaleY;
    if (y < 505.0 || y >= 531.0) return -1;
    struct Button { double left; double right; int action; };
    static constexpr Button buttons[] = {
      { 18.0, 84.0, 0 },   // Search: open LOG and focus its search field
      { 88.0, 154.0, 1 },  // Cycle the active log filter
      { 158.0, 218.0, 2 }, // Pause / resume
      { 222.0, 288.0, 3 }, // Clear current view
      { 292.0, 366.0, 4 }  // Export CSV
    };
    for (const auto& button : buttons) {
      if (x >= button.left && x < button.right) return button.action;
    }
    return -1;
  }

  static bool HitTestMatrixPauseToggle(const RECT& clientRect, POINT point) {
    return HitTestMatrixLogAction(clientRect, point) == 2;
  }

  static int HitTestMatrixSettingToggle(const RECT& clientRect, POINT point) {
    const Canvas c = MakeMatrixCanvas(clientRect, kCoreMonitorThemeMode);
    if (!PtInRect(&c.rect, point)) return -1;
    const double x = (point.x - c.rect.left) / c.scaleX;
    const double y = (point.y - c.rect.top) / c.scaleY;
    if (x < 1158.0 || x >= 1518.0) return -1;
    static constexpr int kToggleY[] = { 547, 579, 611, 643, 675, 707 };
    for (int i = 0; i < 6; ++i) {
      if (y >= kToggleY[i] - 5 && y < kToggleY[i] + 24) return i;
    }
    return -1;
  }

  static bool HitTestMatrixBack(const RECT& clientRect, POINT point) {
    const Canvas c = MakeMatrixCanvas(clientRect, kCoreMonitorThemeMode);
    if (!PtInRect(&c.rect, point)) return false;
    const double x = (point.x - c.rect.left) / c.scaleX;
    const double y = (point.y - c.rect.top) / c.scaleY;
    return y >= 5.0 && y <= 45.0 && x >= 8.0 && x < 250.0;
  }

  static bool HitTestMatrixWindowControl(const RECT& clientRect, POINT point, int& control) {
    const Canvas c = MakeMatrixCanvas(clientRect, kCoreMonitorThemeMode);
    if (!PtInRect(&c.rect, point)) return false;
    const double x = (point.x - c.rect.left) / c.scaleX;
    const double y = (point.y - c.rect.top) / c.scaleY;
    if (y < 5.0 || y >= 45.0 || x < 1438.0 || x >= 1528.0) return false;
    control = std::clamp(static_cast<int>((x - 1438.0) / 30.0), 0, 2);
    return true;
  }
