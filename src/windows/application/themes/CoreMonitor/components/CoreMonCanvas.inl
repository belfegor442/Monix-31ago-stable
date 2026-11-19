#pragma once
  struct Canvas {
    RECT rect {};
    double scaleX = 1.0;
    double scaleY = 1.0;
    double scale = 1.0;
    double dpiFactor = 1.0;
    const ThemePalette* pal = &kGreenCRTPalette;
  };

  static Canvas MakeCanvas(const RECT& clientRect, int themeMode = kCoreMonitorThemeMode) {
    const ThemePalette& pal = GetPalette(themeMode);
    const int clientW = std::max(1, static_cast<int>(clientRect.right - clientRect.left));
    const int clientH = std::max(1, static_cast<int>(clientRect.bottom - clientRect.top));
    // MONIX is a full-window instrument panel. Stretch the logical reference
    // canvas independently on each axis so wide displays do not acquire bars.
    const double scaleX = clientW / static_cast<double>(kDesignWidth);
    const double scaleY = clientH / static_cast<double>(kDesignHeight);
    Canvas c;
    c.rect = clientRect;
    c.scaleX = scaleX;
    c.scaleY = scaleY;
    c.dpiFactor = (std::max)(1.0, static_cast<double>(CoreMonitorTheme::CurrentDpiScale()) / 96.0);
    // GDI maps logical font/geometry units through the window DPI. Keep hit
    // coordinates in physical client pixels, but compensate drawing units so
    // the reference canvas is not scaled twice on HiDPI displays.
    c.scale = (std::min)(scaleX, scaleY);
    c.pal = &pal;
    return c;
  }

  static const ThemePalette& P(const Canvas& c) { return *c.pal; }

  static int X(const Canvas& c, int v) {
    return c.rect.left + static_cast<int>(std::round(v * c.scaleX / c.dpiFactor));
  }

  static int Y(const Canvas& c, int v) {
    return c.rect.top + static_cast<int>(std::round(v * c.scaleY / c.dpiFactor));
  }

  static int S(const Canvas& c, int v) {
    return std::max(1, static_cast<int>(std::round(v * c.scale / c.dpiFactor)));
  }

  static RECT R(const Canvas& c, int x, int y, int w, int h) {
    return RECT { X(c, x), Y(c, y), X(c, x + w), Y(c, y + h) };
  }

  static RECT Pad(const RECT& r, int left, int top, int right, int bottom) {
    return RECT { r.left + left, r.top + top, r.right - right, r.bottom - bottom };
  }

