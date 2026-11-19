#pragma once
  static void DrawPanelBevel(HDC dc, const Canvas& c, int x, int y, int w, int h) {
    RECT outer = R(c, x, y, w, h);
    Fill(dc, outer, s_pal->panel);
    Outline(dc, outer, s_pal->green3);
    Outline(dc, R(c, x + 1, y + 1, w - 2, h - 2), s_pal->green5);
  }

  static void FillRoundRect(HDC dc, const RECT& rect, COLORREF color, int diameter) {
    HRGN region = CreateRoundRectRgn(rect.left, rect.top, rect.right, rect.bottom, diameter, diameter);
    if (!region) return;
    HBRUSH brush = CreateSolidBrush(color);
    if (brush) {
      FillRgn(dc, region, brush);
      DeleteObject(brush);
    }
    DeleteObject(region);
  }

  static void OutlineRoundRect(HDC dc, const RECT& rect, COLORREF color, int diameter) {
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    if (!pen) return;
    HGDIOBJ oldPen = SelectObject(dc, pen);
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, diameter, diameter);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(pen);
  }

  static void AddRoundedRectPath(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& rect, float radius) {
    const float width = rect.Width;
    const float height = rect.Height;
    const float left = rect.X;
    const float top = rect.Y;
    const float right = left + width;
    const float bottom = top + height;
    const float corner = std::min(radius, std::min(width, height) * 0.22f);
    const float bowX = std::min(width * 0.008f, radius * 0.22f);
    const float bowY = std::min(height * 0.006f, radius * 0.18f);
    path.StartFigure();
    path.AddBezier(left + corner, top, left + width * 0.34f, top - bowY,
      left + width * 0.66f, top - bowY, right - corner, top);
    path.AddBezier(right - corner, top, right + bowX, top + height * 0.32f,
      right + bowX, top + height * 0.68f, right - corner, bottom);
    path.AddBezier(right - corner, bottom, left + width * 0.66f, bottom + bowY,
      left + width * 0.34f, bottom + bowY, left + corner, bottom);
    path.AddBezier(left + corner, bottom, left - bowX, top + height * 0.68f,
      left - bowX, top + height * 0.32f, left + corner, top);
    path.CloseFigure();
  }

  static void FillCrtShape(Gdiplus::Graphics& graphics, const Canvas& c, int x, int y, int w, int h,
                           COLORREF color, int radius) {
    Gdiplus::GraphicsPath path;
    const RECT r = R(c, x, y, w, h);
    AddRoundedRectPath(path, Gdiplus::RectF(static_cast<Gdiplus::REAL>(r.left),
      static_cast<Gdiplus::REAL>(r.top), static_cast<Gdiplus::REAL>(r.right - r.left),
      static_cast<Gdiplus::REAL>(r.bottom - r.top)), static_cast<Gdiplus::REAL>(S(c, radius)));
    Gdiplus::SolidBrush brush(Gdiplus::Color(GetRValue(color), GetGValue(color), GetBValue(color)));
    graphics.FillPath(&brush, &path);
  }

  static void OutlineCrtShape(Gdiplus::Graphics& graphics, const Canvas& c, int x, int y, int w, int h,
                              COLORREF color, int radius) {
    Gdiplus::GraphicsPath path;
    const RECT r = R(c, x, y, w, h);
    AddRoundedRectPath(path, Gdiplus::RectF(static_cast<Gdiplus::REAL>(r.left),
      static_cast<Gdiplus::REAL>(r.top), static_cast<Gdiplus::REAL>(r.right - r.left),
      static_cast<Gdiplus::REAL>(r.bottom - r.top)), static_cast<Gdiplus::REAL>(S(c, radius)));
      Gdiplus::Pen pen(Gdiplus::Color(60, GetRValue(color), GetGValue(color), GetBValue(color)),
      static_cast<Gdiplus::REAL>(S(c, 1)));
    graphics.DrawPath(&pen, &path);
  }

  static void DrawCrtScreenEffects(HDC dc, const Canvas& c) {
    if (!c.pal->useScanlines && !c.pal->useVignette) return;

    const RECT screen = R(c, 32, 28, 1474, 964);
    const Gdiplus::RectF glass(
      static_cast<Gdiplus::REAL>(screen.left), static_cast<Gdiplus::REAL>(screen.top),
      static_cast<Gdiplus::REAL>(screen.right - screen.left),
      static_cast<Gdiplus::REAL>(screen.bottom - screen.top));
    Gdiplus::GraphicsPath glassPath;
    AddRoundedRectPath(glassPath, glass, static_cast<Gdiplus::REAL>(S(c, 46)));

    Gdiplus::Graphics graphics(dc);
    if (graphics.GetLastStatus() != Gdiplus::Ok) return;
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeNone);
    graphics.SetCompositingMode(Gdiplus::CompositingModeSourceOver);
    graphics.SetClip(&glassPath, Gdiplus::CombineModeReplace);

    if (c.pal->useVignette) {
      const Gdiplus::REAL edge = static_cast<Gdiplus::REAL>(S(c, 96));
      const Gdiplus::RectF top(glass.X, glass.Y, glass.Width, edge);
      const Gdiplus::RectF bottom(glass.X, glass.Y + glass.Height - edge, glass.Width, edge);
      const Gdiplus::RectF left(glass.X, glass.Y, edge, glass.Height);
      const Gdiplus::RectF right(glass.X + glass.Width - edge, glass.Y, edge, glass.Height);
      Gdiplus::LinearGradientBrush topShade(top, Gdiplus::Color(34, 0, 0, 0), Gdiplus::Color(0, 0, 0, 0), Gdiplus::LinearGradientModeVertical);
      Gdiplus::LinearGradientBrush bottomShade(bottom, Gdiplus::Color(0, 0, 0, 0), Gdiplus::Color(40, 0, 0, 0), Gdiplus::LinearGradientModeVertical);
      Gdiplus::LinearGradientBrush leftShade(left, Gdiplus::Color(30, 0, 0, 0), Gdiplus::Color(0, 0, 0, 0), Gdiplus::LinearGradientModeHorizontal);
      Gdiplus::LinearGradientBrush rightShade(right, Gdiplus::Color(0, 0, 0, 0), Gdiplus::Color(32, 0, 0, 0), Gdiplus::LinearGradientModeHorizontal);
      graphics.FillRectangle(&topShade, top);
      graphics.FillRectangle(&bottomShade, bottom);
      graphics.FillRectangle(&leftShade, left);
      graphics.FillRectangle(&rightShade, right);
    }

    if (c.pal->useScanlines) {
      Gdiplus::SolidBrush scanline(Gdiplus::Color(34, 0, 0, 0));
      const Gdiplus::REAL lineHeight = static_cast<Gdiplus::REAL>(S(c, 1));
      const int pitch = S(c, 3);
      for (int y = screen.top + S(c, 1); y < screen.bottom; y += pitch) {
        graphics.FillRectangle(&scanline, Gdiplus::RectF(
          static_cast<Gdiplus::REAL>(screen.left), static_cast<Gdiplus::REAL>(y),
          static_cast<Gdiplus::REAL>(screen.right - screen.left), lineHeight));
      }
    }

    Gdiplus::Pen glassEdge(Gdiplus::Color(75, 48, 119, 43), static_cast<Gdiplus::REAL>(S(c, 1)));
    graphics.DrawPath(&glassEdge, &glassPath);
  }

  static void DrawOuterFrame(HDC dc, const Canvas& c) {
    const auto& p = P(c);
    if (c.pal->useScanlines && c.pal->useBezel) {
      Gdiplus::Graphics graphics(dc);
      if (graphics.GetLastStatus() != Gdiplus::Ok) return;
      graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
      FillCrtShape(graphics, c, 18, 10, 1500, 1002, RGB(0, 2, 1), 104);
      FillCrtShape(graphics, c, 21, 13, 1494, 996, p.bezel, 96);
      FillCrtShape(graphics, c, 25, 17, 1486, 988, p.bezelEdge, 84);
      FillCrtShape(graphics, c, 29, 21, 1478, 980, p.bezelInner, 72);
      FillCrtShape(graphics, c, 32, 28, 1474, 964, p.black, 60);
      OutlineCrtShape(graphics, c, 18, 10, 1500, 1002, p.bezelEdge, 104);
      Gdiplus::Pen innerEdge(Gdiplus::Color(100, 48, 119, 43), static_cast<Gdiplus::REAL>(S(c, 1)));
      Gdiplus::GraphicsPath innerPath;
      AddRoundedRectPath(innerPath, Gdiplus::RectF(
        static_cast<Gdiplus::REAL>(X(c, 28)), static_cast<Gdiplus::REAL>(Y(c, 20)),
        static_cast<Gdiplus::REAL>(X(c, 1508) - X(c, 28)),
        static_cast<Gdiplus::REAL>(Y(c, 1000) - Y(c, 20))), static_cast<Gdiplus::REAL>(S(c, 72)));
      graphics.DrawPath(&innerEdge, &innerPath);
      Outline(dc, R(c, 44, 72, 1446, 870), p.green5);
      Line(dc, X(c, 50), Y(c, 76), X(c, 1486), Y(c, 76), p.green3, 1);
      Line(dc, X(c, 49), Y(c, 948), X(c, 1486), Y(c, 948), p.green5, 1);
    } else if (c.pal->useBezel) {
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
  }

  static void DrawModernIcon(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx,
                             const wchar_t* fileName, int x, int y, int size, COLORREF tint) {
    if (!fileName || ctx.rootDir.empty()) return;
    const auto path = ctx.rootDir / L"themes" / L"Modern" / L"Assets" / L"Icons" / fileName;
    const std::wstring key = path.wstring() + L"#" + std::to_wstring(static_cast<unsigned long>(tint));
    auto& icons = ModernIconCache();
    auto it = icons.find(key);
    if (it == icons.end()) {
      Gdiplus::Bitmap source(path.c_str(), FALSE);
      if (source.GetLastStatus() != Gdiplus::Ok) return;
      auto bitmap = std::make_unique<Gdiplus::Bitmap>(
        static_cast<INT>(source.GetWidth()), static_cast<INT>(source.GetHeight()), PixelFormat32bppARGB);
      if (bitmap->GetLastStatus() != Gdiplus::Ok) return;
      Gdiplus::Graphics copy(bitmap.get());
      copy.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
      copy.DrawImage(&source, 0, 0, static_cast<INT>(source.GetWidth()), static_cast<INT>(source.GetHeight()));
      Gdiplus::BitmapData data {};
      const Gdiplus::Rect bounds(0, 0, static_cast<INT>(bitmap->GetWidth()), static_cast<INT>(bitmap->GetHeight()));
      if (bitmap->LockBits(&bounds, Gdiplus::ImageLockModeRead | Gdiplus::ImageLockModeWrite,
                           PixelFormat32bppARGB, &data) != Gdiplus::Ok) return;
      for (INT rowIndex = 0; rowIndex < bounds.Height; ++rowIndex) {
        auto* row = static_cast<BYTE*>(data.Scan0) + static_cast<std::ptrdiff_t>(rowIndex) * data.Stride;
        for (INT column = 0; column < bounds.Width; ++column) {
          BYTE* pixel = row + static_cast<std::ptrdiff_t>(column) * 4;
          if (pixel[3] == 0) continue;
          pixel[0] = GetBValue(tint);
          pixel[1] = GetGValue(tint);
          pixel[2] = GetRValue(tint);
        }
      }
      bitmap->UnlockBits(&data);
      it = icons.emplace(key, std::move(bitmap)).first;
    }
    Gdiplus::Graphics graphics(dc);
    graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    graphics.DrawImage(it->second.get(), Gdiplus::Rect(X(c, x), Y(c, y), S(c, size), S(c, size)));
  }

  static std::map<std::wstring, std::unique_ptr<Gdiplus::Bitmap>>& ModernIconCache() {
    static std::map<std::wstring, std::unique_ptr<Gdiplus::Bitmap>> icons;
    return icons;
  }

  static void DrawHeader(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    const auto& p = P(c);
    const Snapshot& s = SnapshotOrDefault(ctx);
    if (p.useRoundedPanels) {
      Text(dc, R(c, 48, 32, 116, 32), L"MONIX", ctx.fonts.title, p.greenBright,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, 174, 40, 270, 22), L"CORE SYSTEM MONITOR", ctx.fonts.smallText, p.green2,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Fill(dc, R(c, 671, 43, 9, 9), RGB(45, 225, 120));
      Text(dc, R(c, 690, 34, 220, 28), L"SYSTEM ONLINE", ctx.fonts.smallText, p.green2,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, 1040, 36, 190, 24), s.uptimeSeconds > 0 ? L"UPTIME  " + Hms(s.uptimeSeconds) : L"UPTIME  --",
        ctx.fonts.smallText, p.green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, 1280, 36, 150, 24), ClockText(), ctx.fonts.smallText, p.textPrimary,
        DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    } else {
      const std::wstring version = ctx.visualReferenceMode ? L"v0.8.7" : MONIX_VERSION_TAG_W;
      Text(dc, R(c, 66, 36, 108, 38), L"MONIX", ctx.fonts.title, p.greenBright,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, p.useGlow);
      Text(dc, R(c, 174, 39, 120, 30), version, ctx.fonts.smallText, p.green2,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, p.useGlow);
      Text(dc, R(c, 550, 36, 430, 30), L"*** MONIX CORE SYSTEM MONITOR ***",
        ctx.fonts.body, p.green2, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      const std::wstring clock = ctx.visualReferenceMode ? L"22:59:41" : ClockText();
      const std::wstring date = ctx.visualReferenceMode ? L"05/24/1986" : DateText();
      Text(dc, R(c, 1097, 38, 140, 28), clock, ctx.fonts.body, p.greenBright,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, 1242, 38, 150, 28), date, ctx.fonts.smallText, p.green3,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, 1398, 38, 92, 28), L"[-] [ ] [X]", ctx.fonts.smallText, p.green3,
        DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
  }

  static void DrawPanel(HDC dc, const Canvas& c, int x, int y, int w, int h, const std::wstring& title, HFONT font, bool center = false) {
    RECT rect = R(c, x, y, w, h);
    Fill(dc, rect, s_pal->panel);
    if (s_pal->useRoundedPanels) {
      HPEN panelPen = CreatePen(PS_SOLID, 1, s_pal->green4);
      HGDIOBJ oldPen = SelectObject(dc, panelPen);
      HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
      RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, S(c, 8), S(c, 8));
      SelectObject(dc, oldBrush);
      SelectObject(dc, oldPen);
      DeleteObject(panelPen);
    } else {
      Outline(dc, rect, s_pal->green3);
      Outline(dc, R(c, x + 1, y + 1, w - 2, h - 2), s_pal->green5);
      if (s_pal->useGlow) {
        HPEN glowPen = CreatePen(PS_SOLID, 1, s_pal->panelGlow);
        HGDIOBJ oldPen = SelectObject(dc, glowPen);
        HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        Rectangle(dc, X(c, x - 1), Y(c, y - 1), X(c, x + w + 1), Y(c, y + h + 1));
        SelectObject(dc, oldBrush);
        SelectObject(dc, oldPen);
        DeleteObject(glowPen);
      }
    }
    RECT titleRect = R(c, x + 10, y + 4, w - 20, 24);
    Text(dc, titleRect, title, font, s_pal->green, (center ? DT_CENTER : DT_LEFT) | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  static void DrawSidebar(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    if (s_pal->useRoundedPanels) {
      DrawModernSidebar(dc, c, ctx);
      return;
    }
    DrawPanel(dc, c, 36, 88, 230, 290, L"MAIN MENU", ctx.fonts.body);
    static const std::array<const wchar_t*, kMenuCount> items {
      L"SYSTEM / OVERVIEW", L"HARDWARE", L"PROCESSES", L"PERFORMANCE",
      L"LOG", L"WINDOWS EVENTS", L"NETWORK", L"SETTINGS"
    };
    const int active = std::clamp(ctx.menuIndex, 0, kMenuCount - 1);
    for (int i = 0; i < kMenuCount; ++i) {
      const int y = 136 + i * 26;
      RECT row = R(c, 46, y, 204, 25);
      const std::wstring prefix = s_pal->useRoundedPanels ? L"" : L"> ";
      if (i == active) {
        Fill(dc, row, s_pal->green);
        RECT glowRow = row;
        OffsetRect(&glowRow, 0, -1);
        Fill(dc, glowRow, s_pal->activeRowGlow);
        OffsetRect(&glowRow, 0, 2);
        Fill(dc, glowRow, s_pal->activeRowGlow);
        Text(dc, R(c, 60, y, 190, 25), prefix + std::wstring(items[i]), ctx.fonts.body, s_pal->activeText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
      } else {
        Text(dc, R(c, 60, y, 190, 25), prefix + std::wstring(items[i]), ctx.fonts.body, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      }
    }

    DrawPanel(dc, c, 36, 390, 230, 178, L"MONIX CORE", ctx.fonts.smallText);
    const Snapshot& s = SnapshotOrDefault(ctx);
    const std::wstring renderer = ctx.rendererName.empty() ? L"N/A" : ShortText(ctx.rendererName, 17);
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
      L"APP........MONIX",
      L"ARCH.......x64",
      L"THREADS...." + (s.threadCount > 0 ? std::to_wstring(s.threadCount) : L"N/A"),
      L"HANDLES...." + (s.handleCount > 0 ? std::to_wstring(s.handleCount) : L"N/A")
    };
    for (int i = 0; i < static_cast<int>(core.size()); ++i) {
      TextLine(dc, c, 44, 420 + i * 20, 208, core[i], ctx.fonts.smallText, ctx.fonts.smallLineHeight, s_pal->green);
    }

    DrawPanel(dc, c, 36, 580, 230, 170, L"SYSTEM INFO", ctx.fonts.smallText);
    const std::wstring cpu = s.cpuBrand[0] ? Utf8ToWide(s.cpuBrand) : L"N/A";
    const std::wstring gpu = s.gpuModel.empty() ? L"N/A" : s.gpuModel;
    const bool ramValid = s.ramSampleValid && s.ramTotalBytes > 0;
    const double ramTotal = ramValid ? BytesToGb(s.ramTotalBytes) : 0.0;
    const std::array<std::wstring, 6> info {
      L"OS.......WINDOWS",
      L"CPU......" + ShortText(cpu, 16),
      L"CORES...." + (s.cpuCores > 0 && s.cpuLogicalCpus > 0 ? std::to_wstring(s.cpuCores) + L"C/" + std::to_wstring(s.cpuLogicalCpus) + L"T" : L"N/A"),
      L"GPU......" + ShortText(gpu, 16),
      L"RAM......" + (ramValid ? Fixed(ramTotal, 0) + L" GB" : L"N/A"),
      L"DRIVER..." + (s.gpuDriverVersion.empty() ? L"UNKNOWN" : ShortText(s.gpuDriverVersion, 13))
    };
    for (int i = 0; i < static_cast<int>(info.size()); ++i) {
      TextLine(dc, c, 44, 620 + i * 20, 208, info[i], ctx.fonts.smallText, ctx.fonts.smallLineHeight, s_pal->green2);
    }

    DrawPanel(dc, c, 36, 762, 230, 172, L"", ctx.fonts.smallText);
    DrawPixelMonix(dc, c, R(c, 80, 802, 116, 88));
  }

  static void DrawModernSidebar(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    DrawPanel(dc, c, 36, 88, 230, 846, L"", ctx.fonts.body);
    Text(dc, R(c, 54, 96, 190, 24), L"MONIX CORE", ctx.fonts.smallText, s_pal->green,
      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    static const std::array<const wchar_t*, kMenuCount> labels {
      L"SYSTEM / OVERVIEW", L"HARDWARE", L"PROCESSES", L"PERFORMANCE",
      L"LOG", L"WINDOWS EVENTS", L"NETWORK", L"SETTINGS"
    };
    static const std::array<const wchar_t*, kMenuCount> subtitles {
      L"OVERVIEW & HEALTH", L"CPU / GPU / MEMORY / STORAGE", L"PROCESS TABLE",
      L"RESOURCE TELEMETRY", L"SESSION EVENT LOG", L"WINDOWS EVENT CHANNELS",
      L"ADAPTERS & CONNECTIONS", L"THEME & SYSTEM CONFIGURATION"
    };
    static const std::array<const wchar_t*, kMenuCount> icons {
      L"overview.png", L"cpu.png", L"cpu.png", L"ram.png",
      L"log.png", L"log.png", L"net.png", L"settings.png"
    };
    const int active = std::clamp(ctx.menuIndex, 0, kMenuCount - 1);
    for (int i = 0; i < kMenuCount; ++i) {
      const int y = 122 + i * 54;
      RECT row = R(c, 44, y, 214, 46);
      if (i == active) {
        Fill(dc, row, s_pal->activeRowGlow);
        HPEN pen = CreatePen(PS_SOLID, S(c, 1), s_pal->green);
        HGDIOBJ oldPen = SelectObject(dc, pen);
        HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        RoundRect(dc, row.left, row.top, row.right, row.bottom, S(c, 8), S(c, 8));
        SelectObject(dc, oldBrush);
        SelectObject(dc, oldPen);
        DeleteObject(pen);
      }
      DrawModernIcon(dc, c, ctx, icons[i], 55, y + 10, 24, s_pal->greenBright);
      const COLORREF labelColor = i == active ? s_pal->greenBright : s_pal->textPrimary;
      Text(dc, R(c, 89, y + 4, 158, 20), labels[i], ctx.fonts.smallText, labelColor,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, 89, y + 23, 158, 16), subtitles[i], ctx.fonts.smallText, s_pal->textDim,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
    Line(dc, X(c, 50), Y(c, 626), X(c, 250), Y(c, 626), s_pal->green5);
    Text(dc, R(c, 54, 642, 190, 22), L"MONIX CORE", ctx.fonts.smallText, s_pal->green2,
      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const std::wstring renderer = ctx.rendererName.empty() ? L"N/A" : ShortText(ctx.rendererName, 20);
    const std::wstring version = L"RENDERER   " + renderer;
    Text(dc, R(c, 54, 674, 190, 18), L"ENGINE       RUNNING", ctx.fonts.smallText, s_pal->textSecondary,
      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, R(c, 54, 698, 190, 18), version, ctx.fonts.smallText, s_pal->green2,
      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    Text(dc, R(c, 54, 722, 190, 18), L"BUILD        DEBUG", ctx.fonts.smallText, s_pal->textSecondary,
      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, R(c, 54, 746, 190, 18), L"ARCH         x64", ctx.fonts.smallText, s_pal->textSecondary,
      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, R(c, 54, 770, 190, 18), L"THREADS      " + (SnapshotOrDefault(ctx).threadCount > 0
      ? std::to_wstring(SnapshotOrDefault(ctx).threadCount) : L"--"), ctx.fonts.smallText, s_pal->textSecondary,
      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, R(c, 70, 856, 140, 58), L"M", ctx.fonts.title, s_pal->green4,
      DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }
