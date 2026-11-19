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

  static void BlitAsset(HDC dc, const Gdiplus::Bitmap* img, const RECT& dest,
                        int srcX = 0, int srcY = 0, int srcW = -1, int srcH = -1) {
    if (!img) return;
    if (dest.right <= dest.left || dest.bottom <= dest.top) return;
    Gdiplus::Bitmap* raw = const_cast<Gdiplus::Bitmap*>(img);
    const int iw = static_cast<int>(raw->GetWidth());
    const int ih = static_cast<int>(raw->GetHeight());
    if (srcW < 0) srcW = iw - srcX;
    if (srcH < 0) srcH = ih - srcY;
    if (srcW <= 0 || srcH <= 0 || srcX < 0 || srcY < 0 || srcX >= iw || srcY >= ih) return;
    if (srcX + srcW > iw) srcW = iw - srcX;
    if (srcY + srcH > ih) srcH = ih - srcY;
    Gdiplus::Graphics gr(dc);
    gr.SetInterpolationMode(Gdiplus::InterpolationModeNearestNeighbor);
    gr.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    gr.SetSmoothingMode(Gdiplus::SmoothingModeNone);
    const Gdiplus::Rect d(dest.left, dest.top, dest.right - dest.left, dest.bottom - dest.top);
    gr.DrawImage(raw, d, srcX, srcY, srcW, srcH, Gdiplus::UnitPixel);
  }

  static void FillAssetPattern(HDC dc, const RECT& dest, const Gdiplus::Bitmap* img) {
    if (!img) return;
    if (dest.right <= dest.left || dest.bottom <= dest.top) return;
    static const Gdiplus::Bitmap* cachedSrc = nullptr;
    static HBRUSH cachedBrush = nullptr;
    if (cachedSrc != img) {
      if (cachedBrush) {
        DeleteObject(cachedBrush);
        cachedBrush = nullptr;
      }
      HBITMAP hbm = nullptr;
      if (const_cast<Gdiplus::Bitmap*>(img)->GetHBITMAP(Gdiplus::Color(255, 0, 0, 0), &hbm) == Gdiplus::Ok && hbm) {
        cachedBrush = CreatePatternBrush(hbm);
        DeleteObject(hbm);
      }
      cachedSrc = img;
    }
    if (!cachedBrush) return;
    HGDIOBJ old = SelectObject(dc, cachedBrush);
    PatBlt(dc, dest.left, dest.top, dest.right - dest.left, dest.bottom - dest.top, PATCOPY);
    SelectObject(dc, old);
  }

  static void Divider(HDC dc, const Canvas& c, int x1, int y, int x2) {
    RECT r = { X(c, x1), Y(c, y), X(c, x2), Y(c, y + 2) };
    if (c.assets && c.assets->dividerLine) {
      BlitAsset(dc, c.assets->dividerLine, r);
    } else {
      Line(dc, r.left, r.top, r.right, r.top, kWin98ButtonShadow);
      Line(dc, r.left, r.top + 1, r.right, r.top + 1, kWin98ButtonHighlight);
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

