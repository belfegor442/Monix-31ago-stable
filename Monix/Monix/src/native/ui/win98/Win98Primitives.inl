#pragma once
  static void Fill(HDC dc, const RECT& rect, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
  }

  static void Line(HDC dc, int x1, int y1, int x2, int y2, COLORREF color, int width = 1) {
    HPEN pen = CreatePen(PS_SOLID, width, color);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    MoveToEx(dc, x1, y1, nullptr);
    LineTo(dc, x2, y2);
    SelectObject(dc, oldPen);
    DeleteObject(pen);
  }

  static void Win98Bevel(HDC dc, const RECT& r, bool sunken) {
    if (sunken) {
      Line(dc, r.left, r.top, r.right - 1, r.top, kWin98ButtonShadow);
      Line(dc, r.left, r.top, r.left, r.bottom - 1, kWin98ButtonShadow);
      Line(dc, r.right - 1, r.top, r.right - 1, r.bottom - 1, kWin98ButtonHighlight);
      Line(dc, r.left, r.bottom - 1, r.right - 1, r.bottom - 1, kWin98ButtonHighlight);
      Line(dc, r.left + 1, r.top + 1, r.right - 2, r.top + 1, kWin98ButtonDkShadow);
      Line(dc, r.left + 1, r.top + 1, r.left + 1, r.bottom - 2, kWin98ButtonDkShadow);
      Line(dc, r.right - 2, r.top + 1, r.right - 2, r.bottom - 2, kWin98LightGray);
      Line(dc, r.left + 1, r.bottom - 2, r.right - 2, r.bottom - 2, kWin98LightGray);
    } else {
      Line(dc, r.left, r.top, r.right - 1, r.top, kWin98ButtonHighlight);
      Line(dc, r.left, r.top, r.left, r.bottom - 1, kWin98ButtonHighlight);
      Line(dc, r.right - 1, r.top, r.right - 1, r.bottom - 1, kWin98ButtonDkShadow);
      Line(dc, r.left, r.bottom - 1, r.right - 1, r.bottom - 1, kWin98ButtonDkShadow);
      Line(dc, r.left + 1, r.top + 1, r.right - 2, r.top + 1, kWin98LightGray);
      Line(dc, r.left + 1, r.top + 1, r.left + 1, r.bottom - 2, kWin98LightGray);
      Line(dc, r.right - 2, r.top + 1, r.right - 2, r.bottom - 2, kWin98ButtonShadow);
      Line(dc, r.left + 1, r.bottom - 2, r.right - 2, r.bottom - 2, kWin98ButtonShadow);
    }
  }

  static void Text(HDC dc, RECT rect, const std::wstring& text, HFONT font, COLORREF color, UINT format) {
    SetBkMode(dc, TRANSPARENT);
    HGDIOBJ oldFont = SelectObject(dc, font);
    SetTextColor(dc, color);
    DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &rect, format);
    SelectObject(dc, oldFont);
  }

  static int MeasureTextWidth(HDC dc, const wchar_t* text, int len, HFONT font) {
    if (!text || len <= 0) return 0;
    bool releaseDc = false;
    if (!dc) {
      dc = GetDC(nullptr);
      releaseDc = true;
    }
    if (!dc) {
      return len * 7;
    }
    HGDIOBJ oldFont = nullptr;
    if (font) oldFont = SelectObject(dc, font);
    SIZE size{};
    int width = len * 7;
    if (GetTextExtentPoint32W(dc, text, len, &size)) {
      width = size.cx;
    }
    if (oldFont) SelectObject(dc, oldFont);
    if (releaseDc) ReleaseDC(nullptr, dc);
    return width;
  }

  static int MeasureTextWidth(HDC dc, const std::wstring& text, HFONT font) {
    return MeasureTextWidth(dc, text.c_str(), static_cast<int>(text.size()), font);
  }

  static void TextLine(HDC dc, const Canvas& c, int x, int y, int w, const std::wstring& text, HFONT font, int lineHeight, COLORREF color) {
    RECT rect = R(c, x, y, w, lineHeight + 4);
    Text(dc, rect, text, font, color, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
  }

