#pragma once
  struct Canvas {
    RECT rect;
    int designW;
    int designH;
    float scale;
    const Win98ThemeFonts* fonts;
    const Win98Assets* assets;
  };

  static float ComputeScale(int clientW, int clientH) {
    const float sx = static_cast<float>(clientW) / static_cast<float>(kDesignWidth);
    const float sy = static_cast<float>(clientH) / static_cast<float>(kDesignHeight);
    return (std::min)(sx, sy);
  }

  static Canvas MakeCanvas(const RECT& client, const Win98ThemeFonts& fonts, const Win98Assets& assets) {
    const int cw = client.right - client.left;
    const int ch = client.bottom - client.top;
    const float scale = ComputeScale(cw, ch);
    const int dw = static_cast<int>(static_cast<float>(kDesignWidth) * scale);
    const int dh = static_cast<int>(static_cast<float>(kDesignHeight) * scale);
    const int ox = client.left + (cw - dw) / 2;
    const int oy = client.top + (ch - dh) / 2;
    return Canvas { { ox, oy, ox + dw, oy + dh }, kDesignWidth, kDesignHeight, scale, &fonts, &assets };
  }

  static int X(const Canvas& c, int designX) {
    return c.rect.left + static_cast<int>(static_cast<float>(designX) * c.scale);
  }

  static int Y(const Canvas& c, int designY) {
    return c.rect.top + static_cast<int>(static_cast<float>(designY) * c.scale);
  }

  static int S(const Canvas& c, int designSize) {
    return (std::max)(1, static_cast<int>(static_cast<float>(designSize) * c.scale));
  }

  static RECT R(const Canvas& c, int x, int y, int w, int h) {
    return { X(c, x), Y(c, y), X(c, x + w), Y(c, y + h) };
  }

  static RECT Pad(const RECT& r, int t, int l, int b, int ri) {
    return { r.left + l, r.top + t, r.right - ri, r.bottom - b };
  }

