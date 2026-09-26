#pragma once
  struct Canvas {
    RECT rect {};
    double scale = 1.0;
    const ThemePalette* pal = &kGreenCRTPalette;
  };

  static Canvas MakeCanvas(const RECT& clientRect, int themeMode = kCoreMonitorThemeMode) {
    const ThemePalette& pal = GetPalette(themeMode);
    const int clientW = std::max(1, static_cast<int>(clientRect.right - clientRect.left));
    const int clientH = std::max(1, static_cast<int>(clientRect.bottom - clientRect.top));
    const double scale = std::min(
      static_cast<double>(clientW) / static_cast<double>(kDesignWidth),
      static_cast<double>(clientH) / static_cast<double>(kDesignHeight));
    const int w = std::max(1, static_cast<int>(std::round(kDesignWidth * scale)));
    const int h = std::max(1, static_cast<int>(std::round(kDesignHeight * scale)));
    const int left = clientRect.left + (clientW - w) / 2;
    const int top = clientRect.top + (clientH - h) / 2;
    Canvas c;
    c.rect = RECT { left, top, left + w, top + h };
    c.scale = scale;
    c.pal = &pal;
    return c;
  }

  static const ThemePalette& P(const Canvas& c) { return *c.pal; }

  static int X(const Canvas& c, int v) {
    return c.rect.left + static_cast<int>(std::round(v * c.scale));
  }

  static int Y(const Canvas& c, int v) {
    return c.rect.top + static_cast<int>(std::round(v * c.scale));
  }

  static int S(const Canvas& c, int v) {
    return std::max(1, static_cast<int>(std::round(v * c.scale)));
  }

  static RECT R(const Canvas& c, int x, int y, int w, int h) {
    return RECT { X(c, x), Y(c, y), X(c, x + w), Y(c, y + h) };
  }

  static RECT Pad(const RECT& r, int left, int top, int right, int bottom) {
    return RECT { r.left + left, r.top + top, r.right - right, r.bottom - bottom };
  }

