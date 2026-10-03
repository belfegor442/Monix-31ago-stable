#pragma once
  static bool HitTestTabs(const RECT& clientRect, POINT point, int& tabIndex) {
    Canvas c = MakeCanvas(clientRect, Win98ThemeFonts{}, Win98Assets{});
    if (!PtInRect(&c.rect, point)) return false;
    const float dx = static_cast<float>(point.x - c.rect.left) / c.scale;
    const float dy = static_cast<float>(point.y - c.rect.top) / c.scale;
    if (dy < 54.0f || dy > 86.0f) return false;
    const int tabW = 110;
    int tabX = 10;
    for (int i = 0; i < 5; ++i) {
      if (dx >= tabX && dx < tabX + tabW) {
        tabIndex = i;
        return true;
      }
      tabX += tabW + 4;
    }
    return false;
  }

  static int HitTestTitleButtons(const RECT& clientRect, POINT point) {
    Canvas c = MakeCanvas(clientRect, Win98ThemeFonts{}, Win98Assets{});
    if (!PtInRect(&c.rect, point)) return -1;
    const float dx = static_cast<float>(point.x - c.rect.left) / c.scale;
    const float dy = static_cast<float>(point.y - c.rect.top) / c.scale;
    if (dy < 4.0f || dy > 22.0f) return -1;
    const float right = 1536.0f;
    if (dx >= right - 66.0f && dx <= right - 48.0f) return 0;
    if (dx >= right - 44.0f && dx <= right - 26.0f) return 1;
    if (dx >= right - 22.0f && dx <= right - 4.0f) return 2;
    return -1;
  }

  static int HitTestLogToolbar(const RECT& clientRect, POINT point, HFONT font) {
    Canvas c = MakeCanvas(clientRect, Win98ThemeFonts{}, Win98Assets{});
    if (!PtInRect(&c.rect, point)) return -1;
    const float dx = static_cast<float>(point.x - c.rect.left) / c.scale;
    const float dy = static_cast<float>(point.y - c.rect.top) / c.scale;
    if (dy < 112.0f || dy > 130.0f) return -1;
    static const std::array<const wchar_t*, 6> toolBtns {{ L"  CLEAR  ", L"  PAUSE  ", L"  SEARCH  ", L"  JSON  ", L"  CSV  ", L"  COPY  " }};
    int tbX = 20;
    for (int ti = 0; ti < 6; ++ti) {
      const int bw = static_cast<int>(MeasureTextWidth(nullptr, toolBtns[ti], static_cast<int>(wcslen(toolBtns[ti])), font) / c.scale) + 12;
      if (dx >= tbX && dx < tbX + bw) return ti;
      tbX += bw + 4;
    }
    if (dx >= 554.0f && dx < 714.0f) return 6;
    return -1;
  }

  static int HitTestLogFilters(const RECT& clientRect, POINT point, HFONT font) {
    Canvas c = MakeCanvas(clientRect, Win98ThemeFonts{}, Win98Assets{});
    if (!PtInRect(&c.rect, point)) return -1;
    const float dx = static_cast<float>(point.x - c.rect.left) / c.scale;
    const float dy = static_cast<float>(point.y - c.rect.top) / c.scale;
    if (dy < 138.0f || dy > 154.0f) return -1;
    static const std::array<const wchar_t*, 5> labels {{ L"ALL", L"INFO", L"WARN", L"ERROR", L"CRIT" }};
    int fbX = 20;
    for (int fi = 0; fi < 5; ++fi) {
      wchar_t buf[32];
      swprintf_s(buf, L"%ls (%04d)", labels[fi], 0);
      const int bw = static_cast<int>(MeasureTextWidth(nullptr, buf, static_cast<int>(wcslen(buf)), font) / c.scale) + 14;
      if (dx >= fbX && dx < fbX + bw) return fi;
      fbX += bw + 4;
    }
    return -1;
  }

  static bool HitTestSettingsCategories(const RECT& clientRect, POINT point, int& category) {
    Canvas c = MakeCanvas(clientRect, Win98ThemeFonts{}, Win98Assets{});
    if (!PtInRect(&c.rect, point)) return false;
    const float dx = static_cast<float>(point.x - c.rect.left) / c.scale;
    const float dy = static_cast<float>(point.y - c.rect.top) / c.scale;
    const int catX = 16;
    const int catY = 114;
    const int catW = 180;
    const int catH = 6 * 24 + 8;
    if (dx < catX || dx > catX + catW || dy < catY || dy > catY + catH) return false;
    int idx = static_cast<int>((dy - catY - 4) / 24);
    if (idx < 0 || idx >= 6) return false;
    category = idx;
    return true;
  }

  struct HitResult {
    bool hit = false;
    int index = -1;
  };

  static HitResult HitTestTaskRow(const RECT& clientRect, POINT point) {
    Canvas c = MakeCanvas(clientRect, Win98ThemeFonts{}, Win98Assets{});
    if (!PtInRect(&c.rect, point)) return {};
    const float dx = static_cast<float>(point.x - c.rect.left) / c.scale;
    const float dy = static_cast<float>(point.y - c.rect.top) / c.scale;
    const int contentY = 96;
    const int tableY = contentY + 42;
    const int rowH = 16;
    const int tableX1 = 16;
    const int tableW = 1480;
    if (dx < tableX1 || dx > tableX1 + tableW) return {};
    const int rowOrigin = tableY + 22;
    if (dy < rowOrigin || dy > rowOrigin + 49 * rowH) return {};
    int row = static_cast<int>((dy - rowOrigin) / rowH);
    if (row < 0 || row >= 49) return {};
    return { true, row };
  }

  static int HitTestTaskToolbar(const RECT& clientRect, POINT point, HFONT font = nullptr) {
    Canvas c = MakeCanvas(clientRect, Win98ThemeFonts{}, Win98Assets{});
    if (!PtInRect(&c.rect, point)) return -1;
    const float dx = static_cast<float>(point.x - c.rect.left) / c.scale;
    const float dy = static_cast<float>(point.y - c.rect.top) / c.scale;
    const int contentY = 96;
    if (dy < contentY + 19 || dy > contentY + 39) return -1;
    static const std::array<const wchar_t*, 3> actions {{ L"  End Task  ", L"  End Process  ", L"  Priority ▼ " }};
    int btnX = 20;
    for (int i = 0; i < 3; ++i) {
      int bw = static_cast<int>(MeasureTextWidth(nullptr, actions[i], static_cast<int>(wcslen(actions[i])), font) / c.scale) + 16;
      if (dx >= btnX && dx < btnX + bw) return i;
      btnX += bw + 6;
    }
    return -1;
  }

  static int HitTestLogScrollbar(const RECT& clientRect, POINT point) {
    Canvas c = MakeCanvas(clientRect, Win98ThemeFonts{}, Win98Assets{});
    if (!PtInRect(&c.rect, point)) return 0;
    const float dx = static_cast<float>(point.x - c.rect.left) / c.scale;
    const float dy = static_cast<float>(point.y - c.rect.top) / c.scale;
    if (dx >= 742 && dx <= 752) {
      if (dy >= 175 && dy <= 185) return 1;
      if (dy >= 951 && dy <= 961) return -1;
    }
    return 0;
  }

  static bool HitTestSettingsToggle(const RECT& clientRect, POINT point, int& toggleIndex) {
    Canvas c = MakeCanvas(clientRect, Win98ThemeFonts{}, Win98Assets{});
    if (!PtInRect(&c.rect, point)) return false;
    const float dx = static_cast<float>(point.x - c.rect.left) / c.scale;
    const float dy = static_cast<float>(point.y - c.rect.top) / c.scale;
    const int contentY = 96;
    const int panelX = 206;
    const int panelW = 1322;
    if (dx < panelX || dx > panelX + panelW) return false;
    if (dy < contentY + 66 || dy > contentY + 870) return false;
    toggleIndex = static_cast<int>((dy - contentY - 66) / 28);
    if (toggleIndex < 0 || toggleIndex > 30) return false;
    const float checkX = static_cast<float>(panelX + panelW - 40);
    if (dx >= checkX && dx <= checkX + 16) return true;
    toggleIndex = -1;
    return false;
  }

  static int HitTestTaskScrollbar(const RECT& clientRect, POINT point) {
    Canvas c = MakeCanvas(clientRect, Win98ThemeFonts{}, Win98Assets{});
    if (!PtInRect(&c.rect, point)) return 0;
    const float dx = static_cast<float>(point.x - c.rect.left) / c.scale;
    const float dy = static_cast<float>(point.y - c.rect.top) / c.scale;
    const int contentY = 96;
    const int tableY = contentY + 42;
    const int tableH = 894 - 84;
    if (dx >= 1496 && dx <= 1510) {
      if (dy >= tableY + 22 && dy <= tableY + 32) return 1;
      if (dy >= tableY + tableH - 14 && dy <= tableY + tableH - 4) return -1;
    }
    return 0;
  }

  static int HitTestScramButton(const RECT& clientRect, POINT point) {
    Canvas c = MakeCanvas(clientRect, Win98ThemeFonts{}, Win98Assets{});
    if (!PtInRect(&c.rect, point)) return -1;
    const float dx = static_cast<float>(point.x - c.rect.left) / c.scale;
    const float dy = static_cast<float>(point.y - c.rect.top) / c.scale;
    const int panelX = 766;
    const int panelY = 490;
    const int panelW = 762;
    const int btnY = panelY + 100;
    const int btnW = (panelW - 44) / 2;
    const int btnH = 28;
    if (dy >= btnY && dy <= btnY + btnH) {
      if (dx >= panelX + 16 && dx <= panelX + 16 + btnW) return 0;
      if (dx >= panelX + 28 + btnW && dx <= panelX + 28 + btnW + btnW) return 1;
    }
    return -1;
  }

  static bool HitTestSettingsAdjust(const RECT& clientRect, POINT point, int& rowIndex, int& direction) {
    Canvas c = MakeCanvas(clientRect, Win98ThemeFonts{}, Win98Assets{});
    if (!PtInRect(&c.rect, point)) return false;
    const float dx = static_cast<float>(point.x - c.rect.left) / c.scale;
    const float dy = static_cast<float>(point.y - c.rect.top) / c.scale;
    const int contentY = 96;
    const int panelX = 206;
    const int panelW = 1322;
    if (dx < panelX || dx > panelX + panelW) return false;
    if (dy < contentY + 66 || dy > contentY + 870) return false;

    int row = static_cast<int>((dy - contentY - 66) / 28);
    if (row < 0 || row > 20) return false;
    rowIndex = row;

    const float rowY = static_cast<float>(contentY + 66 + row * 28);
    const float minusX = static_cast<float>(panelX + panelW - 56);
    const float plusX = static_cast<float>(panelX + panelW - 34);
    if (dx >= minusX && dx <= minusX + 18 && dy >= rowY && dy <= rowY + 20) {
      direction = -1;
      return true;
    }
    if (dx >= plusX && dx <= plusX + 18 && dy >= rowY && dy <= rowY + 20) {
      direction = 1;
      return true;
    }
    rowIndex = -1;
    return false;
  }

