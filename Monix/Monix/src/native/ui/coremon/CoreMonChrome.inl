#pragma once
  static void DrawPanelBevel(HDC dc, const Canvas& c, int x, int y, int w, int h) {
    RECT outer = R(c, x, y, w, h);
    Fill(dc, outer, s_pal->panel);
    Outline(dc, outer, s_pal->green3);
    Outline(dc, R(c, x + 1, y + 1, w - 2, h - 2), s_pal->green5);
  }

  static void DrawVignette(HDC dc, const Canvas& c) {
    const int steps = 18;
    for (int i = 0; i < steps; ++i) {
      const int a = (steps - i) * 2;
      const int inset = S(c, i * 2);
      RECT top { c.rect.left + inset, c.rect.top + inset, c.rect.right - inset, c.rect.top + inset + S(c, 3) };
      RECT bottom { c.rect.left + inset, c.rect.bottom - inset - S(c, 3), c.rect.right - inset, c.rect.bottom - inset };
      RECT left { c.rect.left + inset, c.rect.top + inset, c.rect.left + inset + S(c, 3), c.rect.bottom - inset };
      RECT right { c.rect.right - inset - S(c, 3), c.rect.top + inset, c.rect.right - inset, c.rect.bottom - inset };
      int g = std::max(0, a / 4);
      COLORREF edge = RGB(g / 3, g, g / 3);
      Fill(dc, top, edge);
      Fill(dc, bottom, edge);
      Fill(dc, left, edge);
      Fill(dc, right, edge);
    }
  }

  static void DrawAmbientBands(HDC dc, const Canvas& c) {
    if (!c.pal->useScanlines) return;
    for (int i = 0; i < 80; ++i) {
      const int y0 = 14 + (i * 12);
      const int base = 3 + (i % 3);
      const int bright = ((i % 7) == 0) ? 6 : 0;
      const int flicker = ((i % 13) == 0) ? 3 : 0;
      const int g = base + bright + flicker;
      Fill(dc, R(c, 20, y0, 1496, 1), RGB(0, g, 0));
    }
  }

  static void DrawOuterFrame(HDC dc, const Canvas& c) {
    const auto& p = P(c);
    if (c.pal->useBezel) {
      RECT bezel = R(c, 20, 12, 1498, 1000);
      Fill(dc, bezel, p.bezel);
      RECT bezelHi = R(c, 20, 12, 1498, 14);
      Fill(dc, bezelHi, p.bezelEdge);
      RECT bezelBot = R(c, 20, 998, 1498, 14);
      Fill(dc, bezelBot, p.bezelInner);
      RECT bezelEdge = R(c, 24, 16, 1490, 992);
      Fill(dc, bezelEdge, p.bezelEdge);
      RECT inner = R(c, 28, 20, 1482, 984);
      Fill(dc, inner, p.bezelInner);
      RECT screen = R(c, 32, 28, 1474, 964);
      Fill(dc, screen, p.black);
      Outline(dc, R(c, 44, 72, 1446, 870), p.green5);
      Line(dc, X(c, 50), Y(c, 76), X(c, 1486), Y(c, 76), p.green3, 1);
      Line(dc, X(c, 49), Y(c, 948), X(c, 1486), Y(c, 948), p.green5, 1);
      HPEN bezelPen = CreatePen(PS_SOLID, 1, p.bezelEdge);
      HGDIOBJ oldPen = SelectObject(dc, bezelPen);
      HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
      RoundRect(dc, X(c, 18), Y(c, 10), X(c, 1518), Y(c, 1012), S(c, 16), S(c, 16));
      SelectObject(dc, oldBrush);
      SelectObject(dc, oldPen);
      DeleteObject(bezelPen);
      if (c.pal->useGlow) {
        HPEN innerGlow = CreatePen(PS_SOLID, 1, p.glow);
        oldPen = SelectObject(dc, innerGlow);
        oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        RoundRect(dc, X(c, 30), Y(c, 26), X(c, 1506), Y(c, 998), S(c, 12), S(c, 12));
        SelectObject(dc, oldBrush);
        SelectObject(dc, oldPen);
        DeleteObject(innerGlow);
      }
    } else {
      RECT screen = R(c, 20, 12, 1498, 1000);
      Fill(dc, screen, p.panel);
      Outline(dc, screen, p.green3);
    }
    if (c.pal->useVignette) {
      DrawVignette(dc, c);
    }
  }

  static void DrawHeader(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    const auto& p = P(c);
    Text(dc, R(c, 66, 38, 340, 34), L"MONIX v0.8.7", ctx.fonts.title, p.greenBright, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, p.useGlow);
    Text(dc, R(c, 550, 36, 430, 30), L"*** MONIX CORE SYSTEM MONITOR ***", ctx.fonts.body, p.green2, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, R(c, 1097, 38, 140, 28), ClockText(), ctx.fonts.body, p.greenBright, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const Snapshot& s = SnapshotOrDefault(ctx);
    const std::wstring sysText = s.uptimeSeconds > 0 ? L"UP " + Hms(s.uptimeSeconds) : L"SYSTEM";
    Text(dc, R(c, 1242, 38, 130, 28), sysText, ctx.fonts.smallText, p.green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, R(c, 1377, 38, 108, 28), L"[-] [ ] [X]", ctx.fonts.smallText, p.green2, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  static void DrawPanel(HDC dc, const Canvas& c, int x, int y, int w, int h, const std::wstring& title, HFONT font, bool center = false) {
    RECT rect = R(c, x, y, w, h);
    Fill(dc, rect, s_pal->panel);
    Outline(dc, rect, s_pal->green3);
    Outline(dc, R(c, x + 1, y + 1, w - 2, h - 2), s_pal->green5);
    HPEN glowPen = CreatePen(PS_SOLID, 1, s_pal->panelGlow);
    HGDIOBJ oldPen = SelectObject(dc, glowPen);
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, X(c, x - 1), Y(c, y - 1), X(c, x + w + 1), Y(c, y + h + 1));
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(glowPen);
    RECT titleRect = R(c, x + 10, y + 4, w - 20, 24);
    Text(dc, titleRect, title, font, s_pal->green, (center ? DT_CENTER : DT_LEFT) | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  static void DrawSidebar(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    DrawPanel(dc, c, 36, 88, 230, 290, L"MAIN MENU", ctx.fonts.body);
    static const std::array<const wchar_t*, kMenuCount> items {
      L"OVERVIEW", L"LOGS", L"TASKS", L"USAGE", L"EVENTS", L"SECURITY", L"SHADERS", L"NETWORK", L"SETTINGS"
    };
    const int active = std::clamp(ctx.menuIndex, 0, kMenuCount - 1);
    for (int i = 0; i < kMenuCount; ++i) {
      const int y = 136 + i * 26;
      RECT row = R(c, 46, y, 204, 25);
      if (i == active) {
        Fill(dc, row, s_pal->green);
        RECT glowRow = row;
        OffsetRect(&glowRow, 0, -1);
        Fill(dc, glowRow, s_pal->activeRowGlow);
        OffsetRect(&glowRow, 0, 2);
        Fill(dc, glowRow, s_pal->activeRowGlow);
        Text(dc, R(c, 60, y, 190, 25), L"> " + std::wstring(items[i]), ctx.fonts.body, s_pal->activeText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
      } else {
        Text(dc, R(c, 60, y, 190, 25), L"> " + std::wstring(items[i]), ctx.fonts.body, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      }
    }

    DrawPanel(dc, c, 36, 390, 230, 178, L"MONIX CORE", ctx.fonts.smallText);
    const Snapshot& s = SnapshotOrDefault(ctx);
    const std::wstring renderer = ctx.rendererName.empty() ? L"VULKAN 1.3" : ShortText(ctx.rendererName, 17);
    const std::wstring buildType =
#ifdef NDEBUG
      L"RELEASE"
#else
      L"DEBUG"
#endif
    ;
    const std::array<std::wstring, 7> core {
      L"ENGINE.....RUNNING",
      L"RENDERER..." + renderer,
      L"BUILD......" + buildType,
      L"VERSION....0.8.7-dev",
      L"ARCH.......x64",
      L"THREADS...." + std::to_wstring(std::max(1, s.threadCount > 0 ? s.threadCount : 12)),
      L"HANDLES...." + std::to_wstring(std::max(0, s.handleCount > 0 ? s.handleCount : 31247))
    };
    for (int i = 0; i < static_cast<int>(core.size()); ++i) {
      TextLine(dc, c, 44, 420 + i * 20, 208, core[i], ctx.fonts.smallText, ctx.fonts.smallLineHeight, s_pal->green);
    }

    DrawPanel(dc, c, 36, 580, 230, 170, L"SYSTEM INFO", ctx.fonts.smallText);
    const std::wstring cpu = s.cpuBrand[0] ? Utf8ToWide(s.cpuBrand) : L"RYZEN 5 7000";
    const std::wstring gpu = s.gpuModel.empty() ? L"RTX 5060 Ti" : s.gpuModel;
    const double ramTotal = s.ramTotalBytes ? BytesToGb(s.ramTotalBytes) : 32.0;
    const int cpuCores = s.cpuCores > 0 ? s.cpuCores : 6;
    const int cpuThreads = s.cpuLogicalCpus > 0 ? s.cpuLogicalCpus : 12;
    const std::array<std::wstring, 6> info {
      L"OS.......WIN 11",
      L"CPU......" + ShortText(cpu, 16),
      L"CORES...." + std::to_wstring(cpuCores) + L"C/" + std::to_wstring(cpuThreads) + L"T",
      L"GPU......" + ShortText(gpu, 16),
      L"RAM......" + Fixed(ramTotal, 0) + L" GB",
      L"DRIVER..." + (s.gpuDriverVersion.empty() ? L"UNKNOWN" : ShortText(s.gpuDriverVersion, 13))
    };
    for (int i = 0; i < static_cast<int>(info.size()); ++i) {
      TextLine(dc, c, 44, 620 + i * 20, 208, info[i], ctx.fonts.smallText, ctx.fonts.smallLineHeight, s_pal->green2);
    }

    DrawPanel(dc, c, 36, 762, 230, 172, L"", ctx.fonts.smallText);
    DrawPixelMonix(dc, c, R(c, 80, 802, 116, 88));
  }

