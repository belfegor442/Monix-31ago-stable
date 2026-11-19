#pragma once
  static std::wstring FixedWidthNumber(int value, int width) {
    std::wostringstream out;
    out << std::setw(width) << std::setfill(L'0') << std::max(0, value);
    return out.str();
  }

  static void DrawPixelMonix(HDC dc, const Canvas& c, const RECT& area) {
    static const std::array<const wchar_t*, 7> glyph {
      L"##   ##  ###",
      L"### ### #   #",
      L"####### #   #",
      L"## # ## #   #",
      L"##   ## #   #",
      L"##   ## #   #",
      L"##   ##  ###"
    };
    const int rows = static_cast<int>(glyph.size());
    int cols = 0;
    for (auto row : glyph) {
      cols = std::max(cols, static_cast<int>(wcslen(row)));
    }
    const int cell = std::max(S(c, 3), std::min(static_cast<int>((area.right - area.left) / std::max(1, cols)), static_cast<int>((area.bottom - area.top) / rows)));
    const int left = area.left + ((area.right - area.left) - cols * cell) / 2;
    const int top = area.top + ((area.bottom - area.top) - rows * cell) / 2;
    for (int y = 0; y < rows; ++y) {
      for (int x = 0; glyph[y][x] != 0; ++x) {
        if (glyph[y][x] == L'#') {
          RECT px { left + x * cell, top + y * cell, left + x * cell + cell - 1, top + y * cell + cell - 1 };
          Fill(dc, px, s_pal->green);
        }
      }
    }
  }

