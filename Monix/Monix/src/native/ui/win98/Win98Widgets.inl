#pragma once
  static void Win98Button(HDC dc, const Canvas& c, int x, int y, int w, int h, const std::wstring& text, bool pressed = false) {
    RECT r = R(c, x, y, w, h);
    Fill(dc, r, kWin98ButtonFace);
    Win98Bevel(dc, r, !pressed);
    RECT inner = Pad(r, S(c, pressed ? 3 : 2), S(c, pressed ? 3 : 2), S(c, pressed ? 3 : 2), S(c, pressed ? 3 : 2));
    Text(dc, inner, text, c.fonts->menuFont, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  static void DrawGroupbox(HDC dc, const Canvas& c, int x, int y, int w, int h, const std::wstring& title, HFONT font) {
    RECT outer = R(c, x, y, w, h);
    Fill(dc, outer, kWin98Gray);
    Line(dc, outer.left + S(c, 1), outer.top + S(c, 10), outer.right - S(c, 1), outer.top + S(c, 10), kWin98ButtonShadow);
    Line(dc, outer.left + S(c, 1), outer.top + S(c, 10), outer.left + S(c, 1), outer.bottom - S(c, 1), kWin98ButtonShadow);
    Line(dc, outer.left + S(c, 1), outer.bottom - S(c, 1), outer.right - S(c, 1), outer.bottom - S(c, 1), kWin98ButtonShadow);
    Line(dc, outer.right - S(c, 1), outer.top + S(c, 10), outer.right - S(c, 1), outer.bottom - S(c, 1), kWin98ButtonShadow);
    Line(dc, outer.left, outer.top, outer.right - S(c, 1), outer.top, kWin98ButtonHighlight);
    Line(dc, outer.left, outer.top, outer.left, outer.bottom - S(c, 1), kWin98ButtonHighlight);
    RECT titleRect = { outer.left + S(c, 8), outer.top - S(c, 7), outer.right - S(c, 8), outer.top + S(c, 10) };
    Fill(dc, titleRect, kWin98Gray);
    Text(dc, titleRect, title, font, kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  static void DrawSegmentedBar(HDC dc, const Canvas& c, int x, int y, int w, int h, double pct, COLORREF fillColor) {
    RECT outer = R(c, x, y, w, h);
    Fill(dc, outer, kWin98White);
    Win98Bevel(dc, outer, true);
    const int pad = S(c, 3);
    const int gap = S(c, 1);
    const int segments = 30;
    const int segW = (std::max)(2, static_cast<int>((outer.right - outer.left - pad * 2 - gap * (segments - 1)) / segments));
    const int filled = std::clamp(static_cast<int>(std::round(pct * segments / 100.0)), 0, segments);
    for (int i = 0; i < segments; ++i) {
      RECT seg = {
        outer.left + pad + i * (segW + gap),
        outer.top + S(c, 2),
        outer.left + pad + i * (segW + gap) + segW,
        outer.bottom - S(c, 2)
      };
      if (i < filled) {
        Fill(dc, seg, fillColor);
        Line(dc, seg.left, seg.top, seg.right - 1, seg.top, RGB(255, 255, 255));
        Line(dc, seg.left, seg.top, seg.left, seg.bottom - 1, RGB(255, 255, 255));
        Line(dc, seg.right - 1, seg.top, seg.right - 1, seg.bottom - 1, RGB(64, 64, 64));
        Line(dc, seg.left, seg.bottom - 1, seg.right - 1, seg.bottom - 1, RGB(64, 64, 64));
      } else {
        Fill(dc, seg, RGB(200, 200, 200));
        Line(dc, seg.left, seg.top, seg.right - 1, seg.top, RGB(230, 230, 230));
        Line(dc, seg.left, seg.top, seg.left, seg.bottom - 1, RGB(230, 230, 230));
        Line(dc, seg.right - 1, seg.top, seg.right - 1, seg.bottom - 1, RGB(160, 160, 160));
        Line(dc, seg.left, seg.bottom - 1, seg.right - 1, seg.bottom - 1, RGB(160, 160, 160));
      }
    }
  }

  static void DrawConsoleLine(HDC dc, const Canvas& c, int x, int y, int w, int lineH,
                               const std::wstring& timestamp, const std::wstring& level, const std::wstring& message,
                               HFONT font) {
    RECT rect = R(c, x, y, w, lineH);
    Fill(dc, rect, kWin98ConsoleBg);
    SetBkMode(dc, TRANSPARENT);
    SetBkColor(dc, kWin98ConsoleBg);
    HGDIOBJ oldFont = SelectObject(dc, font);

    SetTextColor(dc, RGB(180, 180, 180));
    RECT tsRect = rect;
    tsRect.right = tsRect.left + S(c, 120);
    DrawTextW(dc, timestamp.c_str(), static_cast<int>(timestamp.size()), &tsRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    RECT levelRect = rect;
    levelRect.left += S(c, 125);
    levelRect.right = levelRect.left + S(c, 80);
    COLORREF levelColor = kWin98White;
    if (level.find(L"WARN") != std::wstring::npos) levelColor = kWin98Yellow;
    else if (level.find(L"ERROR") != std::wstring::npos || level.find(L"FAIL") != std::wstring::npos) levelColor = kWin98Red;
    else if (level.find(L"OK") != std::wstring::npos) levelColor = RGB(0, 200, 0);
    else if (level.find(L"TEMP") != std::wstring::npos) levelColor = RGB(0, 200, 255);
    else if (level.find(L"NET") != std::wstring::npos) levelColor = RGB(0, 200, 255);
    else if (level.find(L"DISK") != std::wstring::npos) levelColor = RGB(255, 200, 0);
    else if (level.find(L"TASK") != std::wstring::npos) levelColor = RGB(100, 200, 255);
    else if (level.find(L"AI") != std::wstring::npos) levelColor = RGB(255, 128, 255);
    SetTextColor(dc, levelColor);
    DrawTextW(dc, level.c_str(), static_cast<int>(level.size()), &levelRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    RECT msgRect = rect;
    msgRect.left += S(c, 210);
    SetTextColor(dc, RGB(220, 220, 220));
    DrawTextW(dc, message.c_str(), static_cast<int>(message.size()), &msgRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);

    SelectObject(dc, oldFont);
  }

  static void DrawMiniGraph(HDC dc, const Canvas& c, int x, int y, int w, int h,
                             const std::vector<double>* vals, COLORREF color, const std::wstring& label,
                             double fallbackBase = 40.0, double fallbackAmp = 20.0, double fallbackPhase = 0.0) {
    RECT graph = R(c, x, y, w, h);
    Fill(dc, graph, kWin98ConsoleBg);
    Win98Bevel(dc, graph, true);

    RECT labelBg = R(c, x + 4, y + 2, 80, 16);
    Fill(dc, labelBg, RGB(0, 40, 80));
    Text(dc, labelBg, label, c.fonts->menuFont, color,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    const int plotL = graph.left + S(c, 4);
    const int plotT = graph.top + S(c, 20);
    const int plotR = graph.right - S(c, 4);
    const int plotB = graph.bottom - S(c, 4);
    const int graphW = plotR - plotL;
    const int graphH = plotB - plotT;
    if (graphW <= 0 || graphH <= 0) return;

    HPEN gridPen = CreatePen(PS_DOT, 1, RGB(50, 50, 50));
    HGDIOBJ oldPen2 = SelectObject(dc, gridPen);
    for (int gy = 25; gy < 100; gy += 25) {
      int py = plotB - static_cast<int>(graphH * gy / 100.0);
      MoveToEx(dc, plotL, py, nullptr);
      LineTo(dc, plotR, py);
    }
    SelectObject(dc, oldPen2);
    DeleteObject(gridPen);

    {
      HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(50, 50, 50));
      HGDIOBJ oldBP = SelectObject(dc, borderPen);
      MoveToEx(dc, plotL, plotB, nullptr);
      LineTo(dc, plotR, plotB);
      LineTo(dc, plotR, plotT);
      SelectObject(dc, oldBP);
      DeleteObject(borderPen);
    }

    std::vector<double> display;
    if (vals && vals->size() >= 2) {
      const std::size_t begin = vals->size() > 60 ? vals->size() - 60 : 0;
      display.assign(vals->begin() + begin, vals->end());
    } else {
      display.resize(60);
      for (std::size_t i = 0; i < display.size(); ++i) {
        double t = static_cast<double>(i) / 60.0;
        display[i] = fallbackBase + fallbackAmp * std::sin(6.28 * t * 3.0 + fallbackPhase) + fallbackAmp * 0.3 * std::sin(6.28 * t * 7.0 + fallbackPhase * 2.0);
      }
    }

    HPEN pen = CreatePen(PS_SOLID, 2, color);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    for (std::size_t i = 0; i < display.size(); ++i) {
      const double v = std::clamp(display[i] / 100.0, 0.0, 1.0);
      const int px = plotL + static_cast<int>(graphW * i / std::max<std::size_t>(1, display.size() - 1));
      const int py = plotB - static_cast<int>(graphH * v);
      if (i == 0) MoveToEx(dc, px, py, nullptr);
      else LineTo(dc, px, py);
    }
    SelectObject(dc, oldPen);
    DeleteObject(pen);

    RECT valRect = { graph.right - S(c, 52), graph.top + S(c, 2), graph.right - S(c, 4), graph.top + S(c, 18) };
    Fill(dc, valRect, RGB(0, 40, 80));
    double lastVal = display.empty() ? 0.0 : display.back();
    Text(dc, valRect, Fixed(lastVal, 0) + L"%", c.fonts->smallFont, color,
         DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

