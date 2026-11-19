#pragma once
  static void Fill(HDC dc, const RECT& rect, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
  }

  static void Outline(HDC dc, const RECT& rect, COLORREF color, int width = 1, int style = PS_SOLID) {
    HPEN pen = CreatePen(style, width, color);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, rect.left, rect.top, rect.right, rect.bottom);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(pen);
  }

  static void Line(HDC dc, int x1, int y1, int x2, int y2, COLORREF color, int width = 1, int style = PS_SOLID) {
    HPEN pen = CreatePen(style, width, color);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    MoveToEx(dc, x1, y1, nullptr);
    LineTo(dc, x2, y2);
    SelectObject(dc, oldPen);
    DeleteObject(pen);
  }

  static void Win98Bevel(HDC dc, const RECT& r, bool sunken = true) {
    COLORREF hi = sunken ? RGB(128,128,128) : RGB(255,255,255);
    COLORREF lo = sunken ? RGB(255,255,255) : RGB(128,128,128);
    Line(dc, r.left, r.top, r.right - 1, r.top, hi);
    Line(dc, r.left, r.top, r.left, r.bottom - 1, hi);
    Line(dc, r.right - 1, r.top, r.right - 1, r.bottom - 1, lo);
    Line(dc, r.left, r.bottom - 1, r.right - 1, r.bottom - 1, lo);
  }

  static void Win98Button(HDC dc, const Canvas& c, int x, int y, int w, int h, const std::wstring& text, bool pressed = false) {
    RECT r = R(c, x, y, w, h);
    Fill(dc, r, c.pal->panel);
    Win98Bevel(dc, r, !pressed);
    if (pressed) {
      RECT inner = R(c, x + 2, y + 2, w - 4, h - 4);
      Win98Bevel(dc, inner, true);
    }
    Text(dc, R(c, x + 4, y + 2, w - 8, h - 4), text, nullptr, c.pal->textPrimary, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
  }

