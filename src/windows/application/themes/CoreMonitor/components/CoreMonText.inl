#pragma once
  static void Text(HDC dc, RECT rect, const std::wstring& text, HFONT font, COLORREF color, UINT format, bool glow = true) {
    SetBkMode(dc, TRANSPARENT);
    HGDIOBJ oldFont = SelectObject(dc, font);
    if (glow) {
      RECT g1 = rect;
      OffsetRect(&g1, 1, 0);
      SetTextColor(dc, s_pal->glowSoft);
      DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &g1, format);
      RECT g2 = rect;
      OffsetRect(&g2, -1, 0);
      SetTextColor(dc, s_pal->glowSoft);
      DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &g2, format);
      RECT g3 = rect;
      OffsetRect(&g3, 0, 1);
      SetTextColor(dc, s_pal->glow);
      DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &g3, format);
    }
    SetTextColor(dc, color);
    DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &rect, format);
    SelectObject(dc, oldFont);
  }

  static void TextLine(HDC dc, const Canvas& c, int x, int y, int w, const std::wstring& text, HFONT font, int lineHeight, COLORREF color) {
    RECT rect = R(c, x, y, w, lineHeight + 6);
    Text(dc, rect, text, font, color, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
  }

  static COLORREF SeverityColor(const std::wstring& text) {
    if (text.find(L"CRIT") != std::wstring::npos) return s_pal->error;
    if (text.find(L"WARN") != std::wstring::npos || text.find(L"[W]") != std::wstring::npos) return s_pal->warn;
    if (text.find(L"ERROR") != std::wstring::npos || text.find(L"FAIL") != std::wstring::npos || text.find(L"[E]") != std::wstring::npos) return s_pal->error;
    return s_pal->green;
  }

