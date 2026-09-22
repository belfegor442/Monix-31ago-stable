#include "MonixApp_full.hpp"
#include "MonixAppHelpers_full.hpp"

void MonixApp::DrawTextRect(HDC dc, const RECT& rect, const std::wstring& text, ColorRole color, HFONT font, UINT format) const {
  SetBkMode(dc, TRANSPARENT);
  HGDIOBJ oldFont = SelectObject(dc, font);

  RECT mainRect = rect;
  SetTextColor(dc, ResolveColor(color));
  DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &mainRect, format);

  SelectObject(dc, oldFont);
}

void MonixApp::DrawTextLine(HDC dc, int x, int y, int width, const std::wstring& text, ColorRole color, HFONT font, UINT format) const {
  RECT rect { x, y, x + width, y + std::max(bodyLineHeight_ + 8, 28) };
  DrawTextRect(dc, rect, text, color, font, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS | format);
}

void MonixApp::DrawPanel(HDC dc, const RECT& rect, const std::wstring& title, ColorRole accent, HFONT titleFont) const {
  FillSolid(dc, rect, RGB(8, 10, 8));
  DrawRectOutline(dc, rect, ResolveColor(ColorRole::Accent));
  RECT header = rect;
  header.bottom = header.top + 38;
  FillSolid(dc, header, RGB(10, 14, 10));
  DrawRectOutline(dc, header, ResolveColor(accent));
  DrawTextRect(dc, RECT { header.left + 12, header.top + 4, header.right - 12, header.bottom }, title, accent, titleFont, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

void MonixApp::DrawProgressBar(HDC dc, const RECT& rect, double pct, ColorRole accent) const {
  FillSolid(dc, rect, RGB(7, 18, 9));
  DrawRectOutline(dc, rect, ResolveColor(ColorRole::Accent));
  RECT fill = ShrinkRect(rect, 2);
  fill.right = fill.left + static_cast<int>((fill.right - fill.left) * std::clamp(pct, 0.0, 100.0) / 100.0);
  if (fill.right > fill.left) {
    FillSolid(dc, fill, ResolveColor(accent));
  }
}

void MonixApp::DrawSparkline(HDC dc, const RECT& rect, const std::vector<double>& values, double maxValue, ColorRole color) const {
  FillSolid(dc, rect, RGB(4, 12, 5));
  DrawRectOutline(dc, rect, ResolveColor(ColorRole::Accent));
  if (values.size() < 2 || maxValue <= 0.0) {
    return;
  }

  HPEN pen = CreatePen(PS_SOLID, 2, ResolveColor(color));
  if (!pen) return;
  HGDIOBJ oldPen = SelectObject(dc, pen);
  const int width = std::max(1L, rect.right - rect.left - 10);
  const int height = std::max(1L, rect.bottom - rect.top - 10);
  const double step = static_cast<double>(width) / static_cast<double>(std::max<std::size_t>(1, values.size() - 1));

  for (std::size_t i = 0; i < values.size(); ++i) {
    const double normalized = std::clamp(values[i] / maxValue, 0.0, 1.0);
    const int x = rect.left + 5 + static_cast<int>(i * step);
    const int y = rect.bottom - 5 - static_cast<int>(normalized * height);
    if (i == 0) {
      MoveToEx(dc, x, y, nullptr);
    } else {
      LineTo(dc, x, y);
    }
  }

  SelectObject(dc, oldPen);
  DeleteObject(pen);
}

RECT MonixApp::ContentRect(const RECT& clientRect) const {
  return RECT { clientRect.left + 72, clientRect.top + 118, clientRect.right - 72, clientRect.bottom - 66 };
}

std::array<RECT, 6> MonixApp::TabRects(const RECT& clientRect) const {
  const int top = 26;
  const int height = 54;
  const int startX = 72;
  const std::array<int, 6> baseWidths { 170, 220, 220, 260, 170, 250 };
  const int badgeWidth = 290;
  const int available = std::max(900, static_cast<int>(clientRect.right - startX - 72 - badgeWidth));
  const double scale = std::min(1.0, static_cast<double>(available) / 1290.0);
  std::array<RECT, 6> rects {};
  int cursor = startX;
  for (std::size_t i = 0; i < rects.size(); ++i) {
    const int width = static_cast<int>(baseWidths[i] * scale);
    rects[i] = RECT { cursor, top, cursor + width, top + height };
    cursor += width;
  }
  return rects;
}

std::wstring MonixApp::ComposeLogLine(const LogEntry& entry) const {
  std::wstring line;
  switch (config_.logViewMode) {
    case LogViewMode::Timeline:
      line = L">> " + entry.time + L" [" + entry.domain + L"] " + entry.severity + L" " + entry.message;
      break;
    case LogViewMode::Compact:
      line = L"[" + entry.severity + L"] " + entry.message;
      break;
    case LogViewMode::Structured:
    default:
      line = L"#" + std::to_wstring(entry.eventId) +
        L" " + entry.time +
        L" " + entry.severity +
        L" " + entry.domain +
        L" mod=" + entry.module +
        L" pid=" + std::to_wstring(entry.processId) +
        L" tid=" + std::to_wstring(entry.threadId) +
        L" :: " + entry.message;
      if (!entry.metadata.empty()) {
        line += L" {" + entry.metadata + L"}";
      }
      break;
  }
  if (entry.repeatCount > 1) {
    line += L" x" + std::to_wstring(entry.repeatCount);
  }
  return line;
}

void MonixApp::DrawBackground(HDC dc, const RECT& clientRect) {
  FillSolid(dc, clientRect, RGB(5, 5, 5));

  const int height = std::max(1L, clientRect.bottom - clientRect.top);
  const int bands = 42;
  for (int index = 0; index < bands; ++index) {
    const int bandTop = clientRect.top + (height * index) / bands;
    const int bandBottom = clientRect.top + (height * (index + 1)) / bands;
    const double position = static_cast<double>(bandTop - clientRect.top) / static_cast<double>(height);
    const double centerBias = 1.0 - std::fabs((position * 2.0) - 1.0);
    const int green = static_cast<int>(10 + centerBias * 12.0);
    RECT bandRect { clientRect.left, bandTop, clientRect.right, std::max(bandTop + 1, bandBottom) };
    FillSolid(dc, bandRect, RGB(4, green, 6));
  }

  RECT topFalloff { clientRect.left, clientRect.top, clientRect.right, clientRect.top + 90 };
  FillSolid(dc, topFalloff, RGB(8, 12, 8));
}

void MonixApp::DrawTabs(HDC dc, const RECT& clientRect) {
  const auto rects = TabRects(clientRect);
  const std::array<std::wstring, 6> labels { L"LOG", L"TASKS", L"HARDWARE", L"NETWORK", L"SCRAM", L"SETTINGS" };

  for (std::size_t i = 0; i < rects.size(); ++i) {
    RECT rect = rects[i];
    const Tab tab = static_cast<Tab>(i);
    const bool active = state_.activeTab == tab;
    FillSolid(dc, rect, active ? RGB(22, 86, 38) : RGB(8, 12, 8));
    DrawRectOutline(dc, rect, active ? ResolveColor(ColorRole::Primary) : ResolveColor(ColorRole::Accent));
    DrawTextRect(dc, rect, labels[i], active ? ColorRole::White : ColorRole::Primary, tabFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  RECT badge {
    rects.back().right + 12,
    rects.back().top,
    clientRect.right - 72,
    rects.back().bottom
  };
  FillSolid(dc, badge, RGB(8, 12, 8));
  DrawRectOutline(dc, badge, ResolveColor(ColorRole::Accent));
  const std::wstring badgeText = L"MONIX CORE 3.0 :: " + state_.snapshot.host;
  DrawTextRect(dc, badge, badgeText, ColorRole::Primary, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

void MonixApp::DrawFooter(HDC dc, const RECT& clientRect) {
  RECT footer { 72, clientRect.bottom - 50, clientRect.right - 72, clientRect.bottom - 18 };
  FillSolid(dc, footer, RGB(8, 12, 8));
  DrawRectOutline(dc, footer, ResolveColor(ColorRole::Accent));

  std::wstring shaderName = L"base";
  std::wstring fontDisplayName = L"Terminal";
  if (!paths_.fontList.empty() && state_.currentFontIndex < static_cast<int>(paths_.fontList.size())) {
    fontDisplayName = paths_.fontList[state_.currentFontIndex].displayName;
  }
  const std::wstring footerText =
    L"Delay " + std::to_wstring(config_.telemetryIntervalMs) + L"ms | "
    + fontDisplayName + L" | "
    + shaderName + L" | "
    L"View " + LogViewModeText(config_.logViewMode) + L" | "
    L"F1 debug | F2 cache | F3 feedback | F4 textures | F5 reload | F6 JSON | F7 CSV | F8 triage | F9 font | F10 shot | F11 demo";
  DrawTextRect(dc, RECT { footer.left + 12, footer.top + 2, footer.right - 12, footer.bottom }, footerText, ColorRole::Dim, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

void MonixApp::DrawToast(HDC dc, const RECT& clientRect) {
  if (state_.toastMessage.empty()) {
    return;
  }

  RECT toast {
    clientRect.right - 390,
    clientRect.bottom - 108,
    clientRect.right - 72,
    clientRect.bottom - 68
  };
  FillSolid(dc, toast, RGB(10, 16, 10));
  DrawRectOutline(dc, toast, ResolveColor(ColorRole::UserInput));
  DrawTextRect(dc, RECT { toast.left + 10, toast.top + 2, toast.right - 10, toast.bottom }, state_.toastMessage, ColorRole::UserInput, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

void MonixApp::DrawClickDebug(HDC dc, const RECT& clientRect) {
  if (!state_.clickDebugMode) return;

  const int cw = clientRect.right - clientRect.left;
  const int ch = clientRect.bottom - clientRect.top;
  if (cw <= 0 || ch <= 0) return;

  double scale = 4.0 * ch / (3.0 * cw);
  int visW = static_cast<int>(cw * scale + 0.5);
  int visX = (cw - visW) / 2;

  DrawRectOutline(dc, RECT { clientRect.left + visX, clientRect.top, clientRect.left + visX + visW, clientRect.top + ch }, RGB(120, 120, 120));

  int cx = clientRect.left + cw / 2;
  int cy = clientRect.top + ch / 2;
  HPEN crossPen = CreatePen(PS_DOT, 1, RGB(100, 100, 100));
  if (crossPen) {
    HGDIOBJ oldCrossPen = SelectObject(dc, crossPen);
    MoveToEx(dc, cx - 20, cy, nullptr);
    LineTo(dc, cx + 20, cy);
    MoveToEx(dc, cx, cy - 20, nullptr);
    LineTo(dc, cx, cy + 20);
    SelectObject(dc, oldCrossPen);
    DeleteObject(crossPen);
  }

  POINT cursorPt {};
  GetCursorPos(&cursorPt);
  ScreenToClient(hwnd_, &cursorPt);
  POINT cursorBmp = MapToViewport(cursorPt);

  HPEN curPen = CreatePen(PS_SOLID, 1, RGB(200, 200, 200));
  if (curPen) {
    HGDIOBJ oldCurPen = SelectObject(dc, curPen);
    int cr = 8;
    Ellipse(dc, cursorBmp.x - cr, cursorBmp.y - cr, cursorBmp.x + cr, cursorBmp.y + cr);
    SelectObject(dc, oldCurPen);
    DeleteObject(curPen);
  }

  if (state_.clickDebugMs > 0 && GetTickCount64() - state_.clickDebugMs < 5000) {
    HPEN hitPen = CreatePen(PS_SOLID, 3, RGB(255, 255, 255));
    HBRUSH hitBrush = CreateSolidBrush(RGB(255, 255, 255));
    if (hitPen || hitBrush) {
      HGDIOBJ oldHitPen = hitPen ? SelectObject(dc, hitPen) : nullptr;
      HGDIOBJ oldBrush = hitBrush ? SelectObject(dc, hitBrush) : nullptr;
      int r = 6;
      Ellipse(dc, state_.clickDebugBmp.x - r, state_.clickDebugBmp.y - r, state_.clickDebugBmp.x + r, state_.clickDebugBmp.y + r);
      if (hitPen) { SelectObject(dc, oldHitPen); DeleteObject(hitPen); }
      if (hitBrush) { SelectObject(dc, oldBrush); DeleteObject(hitBrush); }
    }
  }

  HFONT oldFont = static_cast<HFONT>(SelectObject(dc, smallFont_.get()));
  SetBkMode(dc, OPAQUE);
  SetBkColor(dc, RGB(0, 0, 0));
  SetTextColor(dc, RGB(255, 255, 255));

  wchar_t line1[160];
  swprintf(line1, 160, L"CURSOR WND(%ld,%ld) -> BMP(%ld,%ld) | visX=%d visW=%d cw=%d ch=%d",
    cursorPt.x, cursorPt.y, cursorBmp.x, cursorBmp.y, visX, visW, cw, ch);
  RECT textR1 { clientRect.left + 4, clientRect.bottom - 50, clientRect.right - 4, clientRect.bottom - 30 };
  DrawText(dc, line1, -1, &textR1, DT_LEFT | DT_SINGLELINE);

  wchar_t line2[160];
  if (state_.clickDebugMs > 0 && GetTickCount64() - state_.clickDebugMs < 5000) {
    swprintf(line2, 160, L"CLICK WND(%ld,%ld) -> BMP(%ld,%ld)",
      state_.clickDebugWnd.x, state_.clickDebugWnd.y, state_.clickDebugBmp.x, state_.clickDebugBmp.y);
  } else {
    wcscpy_s(line2, L"Click anywhere to debug mapping");
  }
  RECT textR2 { clientRect.left + 4, clientRect.bottom - 28, clientRect.right - 4, clientRect.bottom - 8 };
  DrawText(dc, line2, -1, &textR2, DT_LEFT | DT_SINGLELINE);

  SelectObject(dc, oldFont);
}

void MonixApp::DrawNotifications(HDC dc, const RECT& clientRect) {
  int y = 84;
  for (std::size_t i = 0; i < state_.notifications.size(); ++i) {
    const auto& item = state_.notifications[i];
    RECT card {
      clientRect.right - kNotificationWidth - 18,
      y,
      clientRect.right - 18,
      y + kNotificationHeight
    };
    FillSolid(dc, card, RGB(10, 14, 10));
    DrawRectOutline(dc, card, ResolveColor(item.color));
    DrawTextRect(dc, RECT { card.left + 12, card.top + 8, card.right - 12, card.top + 28 }, item.title, item.color, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    DrawTextRect(dc, RECT { card.left + 12, card.top + 28, card.right - 12, card.bottom - 8 }, item.message, ColorRole::White, smallFont_.get(), DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
    y += kNotificationHeight + 10;
  }
}

void MonixApp::DrawIntro(HDC dc, const RECT& clientRect) {
  const auto logo = IntroLogo();
  int cellW = 0;
  int cellH = 0;
  int logoWidth = 0;
  int logoHeight = 0;
  int maxColumns = 0;
  ComputeIntroLogoMetrics(clientRect, cellW, cellH, logoWidth, logoHeight, maxColumns);

  const int logoLeft = clientRect.left + ((clientRect.right - clientRect.left) - logoWidth) / 2;
  int y = state_.intro.logoY;
  for (const auto& line : logo) {
    int x = logoLeft;
    for (wchar_t ch : line) {
      if (ch == L'█' || ch == L'░') {
        RECT cell { x, y, x + cellW - 1, y + cellH - 1 };
        FillSolid(dc, cell, ch == L'█' ? ResolveColor(ColorRole::Primary) : ResolveColor(ColorRole::Dim));
      }
      x += cellW;
    }
    y += cellH;
  }

  if (state_.intro.settledAtMs != 0 && GetTickCount64() - state_.intro.settledAtMs >= config_.introCreditDelayMs) {
    const int creditY = state_.intro.logoY + logoHeight + 20 - state_.intro.creditOffset;
    DrawTextRect(dc, RECT { clientRect.left, creditY, clientRect.right, creditY + smallLineHeight_ + 10 }, L"Created by: belfegor442", ColorRole::Dim, bodyFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  DrawTextRect(dc, RECT { clientRect.left, clientRect.bottom - 140, clientRect.right, clientRect.bottom - 88 }, L"Booting native telemetry, S.C.R.A.M watcher and kernel probes...", ColorRole::Dim, bodyFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

bool MonixApp::IsCoreMonitorThemeActive() const {
  return config_.themeMode == monix::ui::kCoreMonitorThemeMode;
}

bool MonixApp::IsWin98ThemeActive() const {
  return config_.themeMode == monix::ui::kWin98ThemeMode;
}

void MonixApp::RenderCoreMonitorTheme(HDC dc, const RECT& clientRect) {
  monix::ui::CoreMonitorThemeContext ctx;
  ctx.snapshot = &state_.snapshot;
  ctx.logs = &state_.logs;
  ctx.counters = &state_.counters;
  ctx.cpuHistory = &state_.cpuHistory;
  ctx.ramHistory = &state_.ramHistory;
  ctx.gpuHistory = &state_.gpuHistory;
  ctx.netHistory = &state_.netHistory;
  ctx.netUploadHistory = &state_.netUploadHistory;
  ctx.config = config_;
  ctx.fonts.title = titleFont_.get();
  ctx.fonts.body = bodyFont_.get();
  ctx.fonts.smallText = smallFont_.get();
  ctx.fonts.logText = logFont_.get();
  ctx.fonts.bodyLineHeight = bodyLineHeight_;
  ctx.fonts.smallLineHeight = smallLineHeight_;
  ctx.fonts.logLineHeight = logLineHeight_;
  ctx.rendererName = openGl_.renderer.empty() ? L"VULKAN 1.3" : openGl_.renderer;
  ctx.shaderName = paths_.crtShaderFile.empty() ? L"crt-lottes-with-bezel" : paths_.crtShaderFile.stem().wstring();
  ctx.fontName = L"Terminal";
  if (!paths_.fontList.empty() && state_.currentFontIndex >= 0 && state_.currentFontIndex < static_cast<int>(paths_.fontList.size())) {
    ctx.fontName = paths_.fontList[state_.currentFontIndex].displayName;
  }
  ctx.menuIndex = state_.coreMonitorMenuIndex;
  ctx.livePaused = state_.livePaused || config_.pauseLiveLogs;
  ctx.frameCount = openGl_.frameCount;
  monix::ui::CoreMonitorTheme::Render(dc, clientRect, ctx);
}

void MonixApp::RenderWin98Theme(HDC dc, const RECT& clientRect) {
  if (!win98AssetsLoaded_) {
    monix::ui::Win98Theme::LoadAssets(win98Assets_, paths_.rootDir);
    win98AssetsLoaded_ = true;
  }
  monix::ui::CoreMonitorThemeContext ctx;
  ctx.snapshot = &state_.snapshot;
  ctx.logs = &state_.logs;
  ctx.counters = &state_.counters;
  ctx.cpuHistory = &state_.cpuHistory;
  ctx.ramHistory = &state_.ramHistory;
  ctx.gpuHistory = &state_.gpuHistory;
  ctx.netHistory = &state_.netHistory;
  ctx.netUploadHistory = &state_.netUploadHistory;
  ctx.config = config_;
  ctx.fonts.title = titleFont_.get();
  ctx.fonts.body = bodyFont_.get();
  ctx.fonts.smallText = smallFont_.get();
  ctx.fonts.logText = logFont_.get();
  ctx.fonts.bodyLineHeight = bodyLineHeight_;
  ctx.fonts.smallLineHeight = smallLineHeight_;
  ctx.fonts.logLineHeight = logLineHeight_;
  ctx.rendererName = openGl_.renderer.empty() ? L"VULKAN 1.3" : openGl_.renderer;
  ctx.shaderName = paths_.crtShaderFile.empty() ? L"crt-lottes-with-bezel" : paths_.crtShaderFile.stem().wstring();
  ctx.fontName = L"Terminal";
  if (!paths_.fontList.empty() && state_.currentFontIndex >= 0 && state_.currentFontIndex < static_cast<int>(paths_.fontList.size())) {
    ctx.fontName = paths_.fontList[state_.currentFontIndex].displayName;
  }
  ctx.menuIndex = state_.coreMonitorMenuIndex;
  ctx.livePaused = state_.livePaused || config_.pauseLiveLogs;
  ctx.frameCount = openGl_.frameCount;
  ctx.updateState = &state_.updateState;
  ctx.settingsCategory = win98SettingsCategory_;
  ctx.taskScroll = state_.taskScroll;
  ctx.selectedTaskPid = win98SelectedTaskPid_;
  monix::ui::Win98Theme::Render(dc, clientRect, ctx, win98Fonts_, win98Assets_, paths_.rootDir);
}

void MonixApp::Render(HDC dc, const RECT& clientRect) {
  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  DrawBackground(dc, clientRect);

  if (!state_.loggedIn) {
    kernel_.Update();
    if (!kernel_.IsRunning()) {
      kernelDisplay_.Draw(dc, clientRect, kernel_, bodyFont_.get(), smallFont_.get(), dpiScale_);
      DrawToast(dc, clientRect);
      DrawClickDebug(dc, clientRect);
      return;
    }
    state_.loggedIn = true;
    state_.intro.active = config_.introEnabled;
    PushLog(L"SYSTEM", L"SUCCESS", L"Kernel initialized — terminal unlocked", ColorRole::Success);
  }

  if (state_.intro.active) {
    DrawIntro(dc, clientRect);
    return;
  }

  if (IsCoreMonitorThemeActive()) {
    RenderCoreMonitorTheme(dc, clientRect);
    DrawToast(dc, clientRect);
    DrawClickDebug(dc, clientRect);
    return;
  }

  if (IsWin98ThemeActive()) {
    RenderWin98Theme(dc, clientRect);
    DrawToast(dc, clientRect);
    DrawClickDebug(dc, clientRect);
    return;
  }

  DrawTabs(dc, clientRect);

  switch (state_.activeTab) {
    case Tab::Log: DrawLogView(dc, clientRect); break;
    case Tab::Tasks: DrawTasksView(dc, clientRect); break;
    case Tab::Hardware: DrawHardwareView(dc, clientRect); break;
    case Tab::Network: DrawNetworkView(dc, clientRect); break;
    case Tab::Scram: DrawScramView(dc, clientRect); break;
    case Tab::Settings: DrawSettingsView(dc, clientRect); break;
  }

  if (state_.taskMenu.visible) {
    DrawTaskContextMenu(dc);
  }

  DrawFooter(dc, clientRect);
  DrawToast(dc, clientRect);
  DrawClickDebug(dc, clientRect);
  DrawNotifications(dc, clientRect);
}

LogToolbarRect MonixApp::LogToolbarRects(const RECT& clientRect) const {
  LogToolbarRect r;
  const RECT outer = ContentRect(clientRect);
  const int btnW = 90;
  const int btnH = 28;
  const int gap = 6;
  const int startY = outer.top + 44;
  int x = outer.left + 14;
  r.clear = { x, startY, x + btnW, startY + btnH }; x += btnW + gap;
  r.pause = { x, startY, x + btnW, startY + btnH }; x += btnW + gap;
  r.search = { x, startY, x + btnW, startY + btnH }; x += btnW + gap;
  r.json = { x, startY, x + btnW, startY + btnH }; x += btnW + gap;
  r.csv = { x, startY, x + btnW, startY + btnH }; x += btnW + gap;
  r.copy = { x, startY, x + btnW, startY + btnH };
  return r;
}

std::array<RECT, 6> MonixApp::LogFilterRects(const RECT& clientRect) const {
  std::array<RECT, 6> rects{};
  const RECT outer = ContentRect(clientRect);
  const int btnH = 26;
  const int gap = 8;
  const int sidebarW = 300;
  const int availableW = (outer.right - sidebarW - 14) - outer.left - 28;
  const int btnW = (availableW - gap * 5) / 6;
  int x = outer.left + 14;
  for (std::size_t i = 0; i < 6; ++i) {
    rects[i] = { x, outer.top + 80, x + btnW, outer.top + 80 + btnH };
    x += btnW + gap;
  }
  return rects;
}

bool MonixApp::HitTestLogToolbar(const RECT& clientRect, POINT point) {
  auto r = LogToolbarRects(clientRect);
  if (PtInRect(&r.clear, point)) {
    state_.logs.clear();
    state_.counters = SessionCounters{};
    state_.logScroll = 0;
    SetToast(L"Logs cleared");
    return true;
  }
  if (PtInRect(&r.pause, point)) {
    state_.livePaused = !state_.livePaused;
    SetToast(state_.livePaused ? L"Live logs paused" : L"Live logs resumed");
    return true;
  }
  if (PtInRect(&r.search, point)) {
    SetToast(L"Search: use Ctrl+F to search logs");
    return true;
  }
  if (PtInRect(&r.json, point)) {
    ExportLogsJson();
    SetToast(L"Exported logs as JSON");
    return true;
  }
  if (PtInRect(&r.csv, point)) {
    ExportLogsCsv();
    SetToast(L"Exported logs as CSV");
    return true;
  }
  if (PtInRect(&r.copy, point)) {
    if (!state_.logs.empty()) {
      std::wstring all;
      for (const auto& e : state_.logs) {
        all += ComposeLogLine(e) + L"\r\n";
      }
      CopyToClipboard(all);
      SetToast(L"Copied all logs to clipboard");
    }
    return true;
  }
  return false;
}

bool MonixApp::HitTestLogFilters(const RECT& clientRect, POINT point) {
  auto rects = LogFilterRects(clientRect);
  const std::array<LogFilter, 6> filters = {
    LogFilter::All, LogFilter::Warn, LogFilter::Net,
    LogFilter::Crit, LogFilter::Err, LogFilter::Kernel
  };
  for (std::size_t i = 0; i < 6; ++i) {
    if (PtInRect(&rects[i], point)) {
      state_.activeLogFilter = filters[i];
      state_.logScroll = 0;
      return true;
    }
  }
  return false;
}

int MonixApp::CountFilteredLogs() const {
  if (state_.activeLogFilter == LogFilter::All) {
    return static_cast<int>(state_.logs.size());
  }
  int count = 0;
  for (const auto& e : state_.logs) {
    switch (state_.activeLogFilter) {
      case LogFilter::Warn:
        if (e.level == LogLevel::Warn) ++count;
        break;
      case LogFilter::Err:
        if (e.level == LogLevel::Error) ++count;
        break;
      case LogFilter::Crit:
        if (e.level == LogLevel::Critical) ++count;
        break;
      case LogFilter::Net:
        if (e.domain == L"NETWORK") ++count;
        break;
      case LogFilter::Kernel:
        if (e.domain == L"KERNEL") ++count;
        break;
      default:
        break;
    }
  }
  return count;
}

void MonixApp::DrawLogToolbar(HDC dc, const RECT& clientRect) {
  auto r = LogToolbarRects(clientRect);
  auto drawBtn = [&](RECT btn, const std::wstring& label, ColorRole accent) {
    FillSolid(dc, btn, RGB(8, 12, 8));
    DrawRectOutline(dc, btn, ResolveColor(accent));
    DrawTextRect(dc, btn, label, accent, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  };

  drawBtn(r.clear, L"CLEAR", ColorRole::White);
  drawBtn(r.pause, state_.livePaused ? L"RESUME" : L"PAUSE", state_.livePaused ? ColorRole::Success : ColorRole::Warning);
  drawBtn(r.search, L"SEARCH", ColorRole::Primary);
  drawBtn(r.json, L"JSON", ColorRole::Dim);
  drawBtn(r.csv, L"CSV", ColorRole::Dim);
  drawBtn(r.copy, L"COPY", ColorRole::Dim);
}

void MonixApp::DrawLogFilterBadges(HDC dc, const RECT& clientRect) {
  auto rects = LogFilterRects(clientRect);
  const std::array<std::wstring, 6> labels = { L"ALL", L"WARN", L"NET", L"CRIT", L"ERR", L"KERNEL" };
  const std::array<ColorRole, 6> colors = {
    ColorRole::White, ColorRole::Warning, ColorRole::Network,
    ColorRole::Fatal, ColorRole::Error, ColorRole::Kernel
  };
  const std::array<int, 6> counts = {
    static_cast<int>(state_.logs.size()),
    state_.counters.warnings,
    state_.counters.network,
    state_.counters.critical,
    state_.counters.errors,
    state_.counters.kernel
  };
  const std::array<LogFilter, 6> filters = {
    LogFilter::All, LogFilter::Warn, LogFilter::Net,
    LogFilter::Crit, LogFilter::Err, LogFilter::Kernel
  };

  for (std::size_t i = 0; i < 6; ++i) {
    const bool active = (state_.activeLogFilter == filters[i]);
    COLORREF bg = active ? RGB(18, 50, 20) : RGB(8, 12, 8);
    FillSolid(dc, rects[i], bg);
    DrawRectOutline(dc, rects[i], active ? ResolveColor(colors[i]) : ResolveColor(ColorRole::Accent));
    std::wstring text = labels[i] + L": " + std::to_wstring(counts[i]);
    RECT textRect = { rects[i].left + 4, rects[i].top, rects[i].right - 4, rects[i].bottom };
    DrawTextRect(dc, textRect, text, active ? colors[i] : ColorRole::Dim, smallFont_.get(),
      DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }
}

void MonixApp::DrawLogColumnHeaders(HDC dc, const RECT& logArea) {
  const int headerH = 26;
  RECT header = { logArea.left, logArea.top, logArea.right, logArea.top + headerH };
  FillSolid(dc, header, RGB(10, 16, 10));
  DrawRectOutline(dc, header, ResolveColor(ColorRole::Accent));

  const int totalW = header.right - header.left;
  const int timeW = static_cast<int>(totalW * 0.12);
  const int catW = static_cast<int>(totalW * 0.18);
  const int subcatW = static_cast<int>(totalW * 0.12);
  int x = header.left + 10;
  DrawTextRect(dc, { x, header.top, x + timeW, header.bottom }, L"TIME", ColorRole::Primary, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  x += timeW;
  DrawTextRect(dc, { x, header.top, x + catW, header.bottom }, L"CATEGORY", ColorRole::Primary, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  x += catW;
  DrawTextRect(dc, { x, header.top, x + subcatW, header.bottom }, L"SUB-CATEGORY", ColorRole::Primary, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  x += subcatW;
  DrawTextRect(dc, { x, header.top, header.right - 10, header.bottom }, L"CONTENT", ColorRole::Primary, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

void MonixApp::DrawLogSidebar(HDC dc, const RECT& sidebarRect) {
  DrawPanel(dc, sidebarRect, L"STATUS", ColorRole::Primary, smallFont_.get());

  const int chartH = 150;
  RECT chartRect = { sidebarRect.left + 14, sidebarRect.top + 46, sidebarRect.right - 14, sidebarRect.top + 46 + chartH };
  FillSolid(dc, chartRect, RGB(4, 4, 5));
  DrawRectOutline(dc, chartRect, ResolveColor(ColorRole::Accent));

  auto drawOverlay = [&](HDC dc, const RECT& rect, const std::vector<double>& values, ColorRole color) {
    if (values.size() < 2) return;
    HPEN pen = CreatePen(PS_SOLID, 2, ResolveColor(color));
    if (!pen) return;
    HGDIOBJ oldPen = SelectObject(dc, pen);
    const int width = std::max(1, static_cast<int>(rect.right - rect.left - 10));
    const int height = std::max(1, static_cast<int>(rect.bottom - rect.top - 10));
    const double step = static_cast<double>(width) / static_cast<double>(std::max<std::size_t>(1, values.size() - 1));
    for (std::size_t i = 0; i < values.size(); ++i) {
      const double normalized = std::clamp(values[i], 0.0, 1.0);
      const int x = rect.left + 5 + static_cast<int>(i * step);
      const int y = rect.bottom - 5 - static_cast<int>(normalized * height);
      if (i == 0) MoveToEx(dc, x, y, nullptr);
      else LineTo(dc, x, y);
    }
    SelectObject(dc, oldPen);
    DeleteObject(pen);
  };

  drawOverlay(dc, chartRect, state_.logWarnHistory,   ColorRole::Warning);
  drawOverlay(dc, chartRect, state_.logErrHistory,    ColorRole::Error);
  drawOverlay(dc, chartRect, state_.logCritHistory,   ColorRole::Fatal);
  drawOverlay(dc, chartRect, state_.logKernelHistory, ColorRole::Kernel);
  drawOverlay(dc, chartRect, state_.logNetHistory,    ColorRole::Network);

  RECT legendRect = { chartRect.left + 4, chartRect.bottom + 2, chartRect.right - 4, chartRect.bottom + 18 };
  const int dotSpacing = (legendRect.right - legendRect.left) / 5;
  auto drawDot = [&](int x, const std::wstring& label, ColorRole c) {
    HBRUSH br = CreateSolidBrush(ResolveColor(c));
    if (!br) return;
    RECT dot = { x, legendRect.top + 4, x + 8, legendRect.bottom - 4 };
    FillRect(dc, &dot, br);
    DeleteObject(br);
    RECT lr = { x + 10, legendRect.top, x + 50, legendRect.bottom };
    DrawTextRect(dc, lr, label, ColorRole::Dim, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  };
  int lx = legendRect.left;
  drawDot(lx, L"WARN", ColorRole::Warning);   lx += dotSpacing;
  drawDot(lx, L"ERR", ColorRole::Error);      lx += dotSpacing;
  drawDot(lx, L"CRIT", ColorRole::Fatal);     lx += dotSpacing;
  drawDot(lx, L"KERN", ColorRole::Kernel);    lx += dotSpacing;
  drawDot(lx, L"NET", ColorRole::Network);

  RECT counterPanel = { sidebarRect.left + 14, chartRect.bottom + 22, sidebarRect.right - 14, sidebarRect.bottom - 14 };
  FillSolid(dc, counterPanel, RGB(8, 10, 8));
  DrawRectOutline(dc, counterPanel, ResolveColor(ColorRole::Accent));

  RECT cTitle = counterPanel;
  cTitle.bottom = cTitle.top + 30;
  FillSolid(dc, cTitle, RGB(10, 14, 10));
  DrawTextRect(dc, cTitle, L"COUNTER", ColorRole::Engine, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

  const int rowH = 28;
  int y = cTitle.bottom + 6;
  auto drawCounter = [&](const std::wstring& label, int value, ColorRole color) {
    if (y + rowH > counterPanel.bottom) return;
    RECT row = { counterPanel.left + 8, y, counterPanel.right - 8, y + rowH };
    DrawTextRect(dc, row, label, ColorRole::Dim, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    RECT valRect = { counterPanel.right - 70, y, counterPanel.right - 8, y + rowH };
    DrawTextRect(dc, valRect, std::to_wstring(value), color, smallFont_.get(), DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    y += rowH;
  };

  drawCounter(L"Warnings:", state_.counters.warnings, ColorRole::Warning);
  drawCounter(L"Error:", state_.counters.errors, ColorRole::Error);
  drawCounter(L"Network:", state_.counters.network, ColorRole::Network);
  drawCounter(L"Critical:", state_.counters.critical, ColorRole::Fatal);
  drawCounter(L"Kernel:", state_.counters.kernel, ColorRole::Kernel);
}

void MonixApp::DrawLogView(HDC dc, const RECT& clientRect) {
  const RECT outer = ContentRect(clientRect);
  DrawPanel(dc, outer, L"LOG CORE", ColorRole::Engine, smallFont_.get());

  const std::wstring counterText =
    L"TOTAL " + std::to_wstring(CountFilteredLogs()) +
    L" | INFO " + std::to_wstring(state_.counters.info) +
    L" | WARN " + std::to_wstring(state_.counters.warnings) +
    L" | ERROR " + std::to_wstring(state_.counters.errors) +
    L" | CRIT " + std::to_wstring(state_.counters.critical);
  DrawTextRect(dc, RECT { outer.left + 220, outer.top + 10, outer.right - 18, outer.top + 38 }, counterText, ColorRole::Dim, smallFont_.get(), DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

  DrawLogToolbar(dc, clientRect);
  DrawLogFilterBadges(dc, clientRect);

  const int sidebarW = 300;
  const int sidebarGap = 14;
  const int colHeaderH = 26;
  const int contentStartY = outer.top + 114;
  RECT sidebarRect = { outer.right - sidebarW - 14, contentStartY, outer.right - 14, outer.bottom - 14 };
  DrawLogSidebar(dc, sidebarRect);

  RECT logArea = { outer.left + 14, contentStartY, sidebarRect.left - sidebarGap, outer.bottom - 14 };
  DrawLogColumnHeaders(dc, logArea);

  RECT listRect = { logArea.left, logArea.top + colHeaderH, logArea.right, logArea.bottom };
  const int visibleLines = VisibleLogLines(listRect);

  std::vector<int> filteredIndices;
  filteredIndices.reserve(state_.logs.size());
  for (int i = 0; i < static_cast<int>(state_.logs.size()); ++i) {
    const auto& e = state_.logs[i];
    switch (state_.activeLogFilter) {
      case LogFilter::All:
        filteredIndices.push_back(i);
        break;
      case LogFilter::Warn:
        if (e.level == LogLevel::Warn) filteredIndices.push_back(i);
        break;
      case LogFilter::Err:
        if (e.level == LogLevel::Error) filteredIndices.push_back(i);
        break;
      case LogFilter::Crit:
        if (e.level == LogLevel::Critical) filteredIndices.push_back(i);
        break;
      case LogFilter::Net:
        if (e.domain == L"NETWORK") filteredIndices.push_back(i);
        break;
      case LogFilter::Kernel:
        if (e.domain == L"KERNEL") filteredIndices.push_back(i);
        break;
    }
  }

  const int totalFiltered = static_cast<int>(filteredIndices.size());
  const int maxScroll = std::max(0, totalFiltered - visibleLines);
  state_.logScroll = std::clamp(state_.logScroll, 0, maxScroll);

  int y = listRect.top;
  if (filteredIndices.empty()) {
    DrawTextRect(dc, listRect, state_.logs.empty() ? L"Waiting for live telemetry logs..." : L"No logs match the current filter.",
      ColorRole::Dim, bodyFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    return;
  }

  const int totalW = listRect.right - listRect.left;
  const int timeW = static_cast<int>(totalW * 0.12);
  const int catW = static_cast<int>(totalW * 0.18);
  const int subcatW = static_cast<int>(totalW * 0.12);

  for (int i = 0; i < visibleLines && state_.logScroll + i < totalFiltered; ++i) {
    const auto& entry = state_.logs[filteredIndices[state_.logScroll + i]];

    RECT rowRect = { listRect.left, y, listRect.right, y + logLineHeight_ + 2 };
    if ((state_.logScroll + i) % 2 == 0) {
      FillSolid(dc, rowRect, RGB(6, 8, 6));
    }

    int x = listRect.left + 6;
    std::wstring timeLabel = entry.time;
    if (entry.sessionId.size() > 4) {
      timeLabel += L" " + entry.sessionId.substr(entry.sessionId.size() - 4);
    }
    DrawTextRect(dc, { x, y, x + timeW - 4, y + logLineHeight_ }, timeLabel, ColorRole::Dim, logFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    x += timeW;
    DrawTextRect(dc, { x, y, x + catW - 4, y + logLineHeight_ }, L"[" + entry.domain + L"]", entry.color, logFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    x += catW;
    DrawTextRect(dc, { x, y, x + subcatW - 4, y + logLineHeight_ }, entry.severity, entry.color, logFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    x += subcatW;
    DrawTextRect(dc, { x, y, listRect.right - 4, y + logLineHeight_ }, entry.message, entry.color, logFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);

    y += logLineHeight_ + 2;
  }
}

void MonixApp::DrawTasksView(HDC dc, const RECT& clientRect) {
  const RECT outer = ContentRect(clientRect);
  RECT tablePanel = outer;
  tablePanel.right -= 380;
  RECT detailPanel = outer;
  detailPanel.left = tablePanel.right + 14;

  DrawPanel(dc, tablePanel, L"TASK SURFACE", ColorRole::Primary, smallFont_.get());
  DrawPanel(dc, detailPanel, L"PROCESS INSPECTOR", ColorRole::Scram, smallFont_.get());

  RECT tableRect = ShrinkRect(tablePanel, 14);
  tableRect.top += 34;
  const int headerHeight = 48;
  RECT header = tableRect;
  header.bottom = header.top + headerHeight;
  FillSolid(dc, header, RGB(8, 24, 10));
  DrawRectOutline(dc, header, ResolveColor(ColorRole::Accent));

  const int width = tableRect.right - tableRect.left;
  const int nameEnd = tableRect.left + static_cast<int>(width * 0.28);
  const int pidEnd = tableRect.left + static_cast<int>(width * 0.39);
  const int cpuEnd = tableRect.left + static_cast<int>(width * 0.51);
  const int ramEnd = tableRect.left + static_cast<int>(width * 0.67);
  const int gpuEnd = tableRect.left + static_cast<int>(width * 0.79);
  const int priEnd = tableRect.left + static_cast<int>(width * 0.89);

  DrawTextRect(dc, RECT { tableRect.left + 10, header.top, nameEnd - 6, header.bottom }, L"PROCESS", ColorRole::Primary, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  DrawTextRect(dc, RECT { nameEnd + 6, header.top, pidEnd - 6, header.bottom }, L"PID", ColorRole::Primary, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  DrawTextRect(dc, RECT { pidEnd + 6, header.top, cpuEnd - 6, header.bottom }, L"CPU", ColorRole::Primary, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  DrawTextRect(dc, RECT { cpuEnd + 6, header.top, ramEnd - 6, header.bottom }, L"RAM", ColorRole::Primary, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  DrawTextRect(dc, RECT { ramEnd + 6, header.top, gpuEnd - 6, header.bottom }, L"GPU", ColorRole::Primary, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  DrawTextRect(dc, RECT { gpuEnd + 6, header.top, priEnd - 6, header.bottom }, L"PRI", ColorRole::Primary, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  DrawTextRect(dc, RECT { priEnd + 6, header.top, tableRect.right - 6, header.bottom }, L"STATE", ColorRole::Primary, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

  const int rowHeight = std::max(38, bodyLineHeight_ + 14);
  const int visibleRows = VisibleTaskRows(tableRect);
  const int maxScroll = std::max(0, static_cast<int>(state_.snapshot.processes.size()) - visibleRows);
  state_.taskScroll = std::clamp(state_.taskScroll, 0, maxScroll);
  const std::size_t subGigabyteProcesses = std::count_if(state_.snapshot.processes.begin(), state_.snapshot.processes.end(), [](const ProcessInfo& process) {
    return process.ramBytes < 1024ull * 1024ull * 1024ull;
  });
  const auto cpuColor = [&](const ProcessInfo& process) {
    if (process.cpuPct >= 35.0 || (state_.snapshot.cpuPct >= 70.0 && process.cpuPct >= 12.0)) return ColorRole::Warning;
    if (process.cpuPct >= 8.0) return ColorRole::Primary;
    return ColorRole::White;
  };
  const auto ramColor = [&](const ProcessInfo& process) {
    if (state_.snapshot.ramTotalBytes == 0) return ColorRole::White;
    const double share = (static_cast<double>(process.ramBytes) / static_cast<double>(state_.snapshot.ramTotalBytes)) * 100.0;
    if (process.ramBytes < 1024ull * 1024ull * 1024ull && subGigabyteProcesses >= 8) return ColorRole::White;
    if (share >= 10.0 || process.ramBytes >= 3ull * 1024ull * 1024ull * 1024ull) return ColorRole::Error;
    if (share >= 4.0 || process.ramBytes >= 1024ull * 1024ull * 1024ull) return ColorRole::Warning;
    return ColorRole::White;
  };
  const auto gpuColor = [&](const ProcessInfo& process) {
    if (process.gpuPct >= 50.0) return ColorRole::Error;
    if (process.gpuPct >= 15.0 || (state_.snapshot.gpuPct >= 70.0 && process.gpuPct >= 8.0)) return ColorRole::Warning;
    return ColorRole::White;
  };

  for (int row = 0; row < visibleRows; ++row) {
    const int processIndex = state_.taskScroll + row;
    if (processIndex >= static_cast<int>(state_.snapshot.processes.size())) {
      break;
    }

    RECT rowRect {
      tableRect.left,
      header.bottom + row * rowHeight,
      tableRect.right,
      header.bottom + (row + 1) * rowHeight
    };

    const auto& process = state_.snapshot.processes[processIndex];
    const bool selected = processIndex == state_.selectedTaskIndex;
    const bool tracked = process.pid == state_.trackedPid;

    FillSolid(dc, rowRect, selected ? RGB(18, 44, 20) : RGB(4, 12, 5));
    DrawRectOutline(dc, rowRect, tracked ? ResolveColor(ColorRole::Scram) : ResolveColor(ColorRole::Accent));

    DrawTextLine(dc, rowRect.left + 10, rowRect.top + 7, nameEnd - rowRect.left - 16, process.name, ColorRole::White, bodyFont_.get());
    DrawTextLine(dc, nameEnd + 6, rowRect.top + 7, pidEnd - nameEnd - 12, std::to_wstring(process.pid), ColorRole::Dim, bodyFont_.get());
    DrawTextLine(dc, pidEnd + 6, rowRect.top + 7, cpuEnd - pidEnd - 12, FormatPercent(process.cpuPct), cpuColor(process), bodyFont_.get());
    DrawTextLine(dc, cpuEnd + 6, rowRect.top + 7, ramEnd - cpuEnd - 12, FormatBytes(process.ramBytes), ramColor(process), bodyFont_.get());
    DrawTextLine(dc, ramEnd + 6, rowRect.top + 7, gpuEnd - ramEnd - 12, FormatPercent(process.gpuPct), gpuColor(process), bodyFont_.get());
    DrawTextLine(dc, gpuEnd + 6, rowRect.top + 7, priEnd - gpuEnd - 12, process.priority, ColorRole::Dim, bodyFont_.get());
    DrawTextLine(dc, priEnd + 6, rowRect.top + 7, tableRect.right - priEnd - 12, process.status, tracked ? ColorRole::Scram : ColorRole::Primary, bodyFont_.get());
  }

  const int selectedIndex = std::clamp(state_.selectedTaskIndex, 0, std::max(0, static_cast<int>(state_.snapshot.processes.size()) - 1));
  const ProcessInfo* selected = state_.snapshot.processes.empty() ? nullptr : &state_.snapshot.processes[selectedIndex];

  if (selected) {
    DrawTextLine(dc, detailPanel.left + 18, detailPanel.top + 56, detailPanel.right - detailPanel.left - 36, L"Name: " + selected->name, ColorRole::White, bodyFont_.get());
    DrawTextLine(dc, detailPanel.left + 18, detailPanel.top + 96, detailPanel.right - detailPanel.left - 36, L"PID: " + std::to_wstring(selected->pid), ColorRole::Dim, bodyFont_.get());
    DrawTextLine(dc, detailPanel.left + 18, detailPanel.top + 136, detailPanel.right - detailPanel.left - 36, L"PPID: " + std::to_wstring(selected->parentPid) + L" | Session: " + std::to_wstring(selected->sessionId), ColorRole::Dim, bodyFont_.get());
    DrawTextLine(dc, detailPanel.left + 18, detailPanel.top + 176, detailPanel.right - detailPanel.left - 36, L"CPU: " + FormatPercent(selected->cpuPct), cpuColor(*selected), bodyFont_.get());
    DrawTextLine(dc, detailPanel.left + 18, detailPanel.top + 216, detailPanel.right - detailPanel.left - 36, L"RAM: " + FormatBytes(selected->ramBytes), ramColor(*selected), bodyFont_.get());
    DrawTextLine(dc, detailPanel.left + 18, detailPanel.top + 256, detailPanel.right - detailPanel.left - 36, L"GPU: " + FormatPercent(selected->gpuPct), gpuColor(*selected), bodyFont_.get());
    DrawTextLine(dc, detailPanel.left + 18, detailPanel.top + 296, detailPanel.right - detailPanel.left - 36, L"Priority: " + selected->priority + L" | " + selected->status, ColorRole::White, bodyFont_.get());
    DrawTextLine(dc, detailPanel.left + 18, detailPanel.top + 336, detailPanel.right - detailPanel.left - 36, L"GUID: " + selected->processGuid, ColorRole::Dim, smallFont_.get());
    DrawTextLine(dc, detailPanel.left + 18, detailPanel.top + 370, detailPanel.right - detailPanel.left - 36, L"Tracked in S.C.R.A.M: " + std::wstring(selected->pid == state_.trackedPid ? L"YES" : L"NO"), selected->pid == state_.trackedPid ? ColorRole::Scram : ColorRole::Dim, bodyFont_.get());
  }

  DrawTextLine(dc, detailPanel.left + 18, detailPanel.top + 414, detailPanel.right - detailPanel.left - 36, L"Process count: " + std::to_wstring(state_.snapshot.processCount), ColorRole::Dim, smallFont_.get());
  DrawTextLine(dc, detailPanel.left + 18, detailPanel.top + 446, detailPanel.right - detailPanel.left - 36, L"Thread count: " + std::to_wstring(state_.snapshot.threadCount), ColorRole::Dim, smallFont_.get());
  DrawTextLine(dc, detailPanel.left + 18, detailPanel.top + 478, detailPanel.right - detailPanel.left - 36, L"Handles: " + std::to_wstring(state_.snapshot.handleCount), ColorRole::Dim, smallFont_.get());
  DrawTextLine(dc, detailPanel.left + 18, detailPanel.top + 510, detailPanel.right - detailPanel.left - 36, L"Queue length: " + std::to_wstring(state_.snapshot.processorQueueLength), ColorRole::Kernel, smallFont_.get());

  DrawTextRect(dc, RECT { detailPanel.left + 16, detailPanel.bottom - 170, detailPanel.right - 16, detailPanel.bottom - 20 }, L"Custom menu:\nInspect\nTrack in S.C.R.A.M\nCopy PID\nPriority HIGH\nPriority LOW\nRefresh snapshot\n\nRight click any row to open it.", ColorRole::Dim, smallFont_.get(), DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
}

void MonixApp::DrawHardwareView(HDC dc, const RECT& clientRect) {
  const RECT outer = ContentRect(clientRect);

  const double ramPct = state_.snapshot.ramTotalBytes == 0 ? 0.0 :
    (static_cast<double>(state_.snapshot.ramUsedBytes) / static_cast<double>(state_.snapshot.ramTotalBytes)) * 100.0;

  RECT topPanel = outer;
  topPanel.bottom = outer.top + 240;
  RECT midLeft = outer;
  midLeft.top = topPanel.bottom + 14;
  midLeft.right = outer.left + (outer.right - outer.left) / 2 - 7;
  midLeft.bottom = midLeft.top + 200;
  RECT midRight = outer;
  midRight.top = topPanel.bottom + 14;
  midRight.left = midLeft.right + 14;
  midRight.bottom = midRight.top + 200;
  RECT botLeft = outer;
  botLeft.top = midLeft.bottom + 14;
  botLeft.right = midLeft.right;
  botLeft.bottom = botLeft.top + 160;
  RECT botRight = outer;
  botRight.top = midRight.bottom + 14;
  botRight.left = midLeft.right + 14;
  botRight.bottom = botRight.top + 160;

  DrawPanel(dc, topPanel, L"HARDWARE OVERVIEW", ColorRole::Primary, smallFont_.get());
  DrawPanel(dc, midLeft, L"CPU & THERMAL", ColorRole::Warning, smallFont_.get());
  DrawPanel(dc, midRight, L"MEMORY", ColorRole::Thermal, smallFont_.get());
  DrawPanel(dc, botLeft, L"STORAGE & DISK", ColorRole::Storage, smallFont_.get());
  DrawPanel(dc, botRight, L"NETWORK ADAPTER", ColorRole::Network, smallFont_.get());

  RECT cpuBar { topPanel.left + 22, topPanel.top + 64, topPanel.right - 320, topPanel.top + 88 };
  RECT ramBar { topPanel.left + 22, topPanel.top + 112, topPanel.right - 320, topPanel.top + 136 };
  RECT gpuBar { topPanel.left + 22, topPanel.top + 160, topPanel.right - 320, topPanel.top + 184 };
  DrawTextLine(dc, cpuBar.left, cpuBar.top - 24, 320, L"CPU  " + BuildBar(state_.snapshot.cpuPct) + L"  " + FormatPercent(state_.snapshot.cpuPct), ColorRole::Primary, bodyFont_.get());
  DrawProgressBar(dc, cpuBar, state_.snapshot.cpuPct, state_.snapshot.cpuPct >= 85.0 ? ColorRole::Warning : ColorRole::Success);
  DrawTextLine(dc, ramBar.left, ramBar.top - 24, 320, L"RAM  " + BuildBar(ramPct) + L"  " + FormatPercent(ramPct), ColorRole::Primary, bodyFont_.get());
  DrawProgressBar(dc, ramBar, ramPct, ramPct >= 82.0 ? ColorRole::Warning : ColorRole::Success);
  DrawTextLine(dc, gpuBar.left, gpuBar.top - 24, 320, L"GPU  " + BuildBar(state_.snapshot.gpuPct) + L"  " + FormatPercent(state_.snapshot.gpuPct), ColorRole::Primary, bodyFont_.get());
  DrawProgressBar(dc, gpuBar, state_.snapshot.gpuPct, state_.snapshot.gpuPct >= 85.0 ? ColorRole::Warning : ColorRole::Success);

  RECT cpuSpark { topPanel.right - 290, topPanel.top + 56, topPanel.right - 24, topPanel.top + 102 };
  RECT ramSpark { topPanel.right - 290, topPanel.top + 108, topPanel.right - 24, topPanel.top + 154 };
  RECT gpuSpark { topPanel.right - 290, topPanel.top + 160, topPanel.right - 24, topPanel.top + 206 };
  DrawSparkline(dc, cpuSpark, state_.cpuHistory, 100.0, ColorRole::Success);
  DrawSparkline(dc, ramSpark, state_.ramHistory, 100.0, ColorRole::Thermal);
  DrawSparkline(dc, gpuSpark, state_.gpuHistory, 100.0, ColorRole::Engine);

  DrawTextLine(dc, topPanel.left + 22, topPanel.top + 210, topPanel.right - topPanel.left - 44,
    L"Host: " + state_.snapshot.host + L"  |  Uptime: " + FormatDuration(state_.snapshot.uptimeSeconds),
    ColorRole::Dim, smallFont_.get());

  DrawTextLine(dc, midLeft.left + 20, midLeft.top + 56, midLeft.right - midLeft.left - 40, L"CPU temp: " + FormatTemperature(state_.snapshot.cpuCoreTempC, state_.snapshot.cpuCoreTempC), ColorRole::Warning, bodyFont_.get());
  DrawTextLine(dc, midLeft.left + 20, midLeft.top + 96, midLeft.right - midLeft.left - 40, L"GPU temp: " + FormatTemperature(state_.snapshot.gpuTempC, state_.snapshot.gpuTempEstimated), ColorRole::Warning, bodyFont_.get());
  DrawTextLine(dc, midLeft.left + 20, midLeft.top + 136, midLeft.right - midLeft.left - 40, L"Storage temp: " + FormatTemperature(state_.snapshot.storageTempC, state_.snapshot.storageTempEstimated), ColorRole::Warning, bodyFont_.get());
  DrawTextLine(dc, midLeft.left + 20, midLeft.top + 176, midLeft.right - midLeft.left - 40, L"Queue: " + std::to_wstring(state_.snapshot.processorQueueLength) + L"  |  Ctx sw/s: " + std::to_wstring(state_.snapshot.contextSwitchesPerSec), ColorRole::Kernel, bodyFont_.get());

  DrawTextLine(dc, midRight.left + 20, midRight.top + 56, midRight.right - midRight.left - 40, L"Total: " + FormatBytes(state_.snapshot.ramTotalBytes), ColorRole::Primary, bodyFont_.get());
  DrawTextLine(dc, midRight.left + 20, midRight.top + 96, midRight.right - midRight.left - 40, L"Used: " + FormatBytes(state_.snapshot.ramUsedBytes), ColorRole::Warning, bodyFont_.get());
  DrawTextLine(dc, midRight.left + 20, midRight.top + 136, midRight.right - midRight.left - 40, L"Pagefile: " + FormatBytes(state_.snapshot.pageFileUsedBytes) + L" / " + FormatBytes(state_.snapshot.pageFileTotalBytes), ColorRole::Dim, bodyFont_.get());
  DrawTextLine(dc, midRight.left + 20, midRight.top + 176, midRight.right - midRight.left - 40, L"IRPs/s: " + std::to_wstring(state_.snapshot.interruptsPerSec) + L"  |  Syscalls: " + std::to_wstring(state_.snapshot.systemCallsPerSec), ColorRole::Kernel, bodyFont_.get());

  DrawTextLine(dc, botLeft.left + 20, botLeft.top + 56, botLeft.right - botLeft.left - 40, L"Disk read: " + FormatRate(state_.snapshot.diskReadBytesPerSec), ColorRole::Primary, bodyFont_.get());
  DrawTextLine(dc, botLeft.left + 20, botLeft.top + 96, botLeft.right - botLeft.left - 40, L"Disk write: " + FormatRate(state_.snapshot.diskWriteBytesPerSec), ColorRole::Primary, bodyFont_.get());
  DrawTextLine(dc, botLeft.left + 20, botLeft.top + 136, botLeft.right - botLeft.left - 40, L"Processes: " + std::to_wstring(state_.snapshot.processCount) + L"  |  Threads: " + std::to_wstring(state_.snapshot.threadCount) + L"  |  Handles: " + std::to_wstring(state_.snapshot.handleCount), ColorRole::Dim, bodyFont_.get());

  DrawTextLine(dc, botRight.left + 20, botRight.top + 56, botRight.right - botRight.left - 40, L"Upload: " + FormatRate(state_.snapshot.netUpBytesPerSec), ColorRole::Network, bodyFont_.get());
  DrawTextLine(dc, botRight.left + 20, botRight.top + 96, botRight.right - botRight.left - 40, L"Download: " + FormatRate(state_.snapshot.netDownBytesPerSec), ColorRole::Network, bodyFont_.get());
  DrawTextLine(dc, botRight.left + 20, botRight.top + 136, botRight.right - botRight.left - 40, L"Inbound: " + std::to_wstring(state_.snapshot.inboundConnections) + L"  |  Outbound: " + std::to_wstring(state_.snapshot.outboundConnections), ColorRole::Dim, bodyFont_.get());
}

void MonixApp::DrawNetworkView(HDC dc, const RECT& clientRect) {
  const RECT outer = ContentRect(clientRect);
  RECT statsPanel = outer;
  statsPanel.bottom = outer.top + 188;
  RECT flowPanel = outer;
  flowPanel.top = statsPanel.bottom + 14;
  flowPanel.right = outer.left + static_cast<int>((outer.right - outer.left) * 0.62);
  flowPanel.bottom = outer.bottom - 226;
  RECT detailPanel = outer;
  detailPanel.left = flowPanel.right + 14;
  detailPanel.top = statsPanel.bottom + 14;
  detailPanel.bottom = flowPanel.bottom;
  RECT logPanel = outer;
  logPanel.top = flowPanel.bottom + 14;

  DrawPanel(dc, statsPanel, L"NETWORK OVERVIEW", ColorRole::Engine, smallFont_.get());
  DrawPanel(dc, flowPanel, L"LIVE SOCKET FLOWS", ColorRole::Network, smallFont_.get());
  DrawPanel(dc, detailPanel, L"NETWORK DIAGNOSTICS", ColorRole::Primary, smallFont_.get());
  DrawPanel(dc, logPanel, L"NETWORK EVENT LOG", ColorRole::Engine, smallFont_.get());

  const auto historyMax = [](const std::vector<double>& values, double minimum) {
    double peak = minimum;
    for (double value : values) {
      peak = std::max(peak, value);
    }
    return peak;
  };

  const auto topFlow = std::max_element(state_.snapshot.flows.begin(), state_.snapshot.flows.end(), [](const NetworkFlow& left, const NetworkFlow& right) {
    return left.activeConnections < right.activeConnections;
  });
  const std::wstring busiestFlow = topFlow == state_.snapshot.flows.end() ?
    L"Awaiting socket inventory" :
    topFlow->name + L" (" + std::to_wstring(topFlow->activeConnections) + L")";

  const int columnWidth = (statsPanel.right - statsPanel.left - 42) / 3;
  const int cardHeight = 52;
  const std::array<std::wstring, 6> captions {
    L"Download: " + FormatRate(state_.snapshot.netDownBytesPerSec),
    L"Upload: " + FormatRate(state_.snapshot.netUpBytesPerSec),
    L"Latency: " + std::to_wstring(state_.snapshot.latencyMs) + L"ms",
    L"Established: " + std::to_wstring(state_.snapshot.outboundConnections),
    L"Listening: " + std::to_wstring(state_.snapshot.inboundConnections),
    L"Top talker: " + busiestFlow
  };

  for (int i = 0; i < static_cast<int>(captions.size()); ++i) {
    const int row = i / 3;
    const int column = i % 3;
    RECT card {
      statsPanel.left + 16 + column * columnWidth,
      statsPanel.top + 54 + row * (cardHeight + 12),
      statsPanel.left + 16 + (column + 1) * columnWidth - 12,
      statsPanel.top + 54 + row * (cardHeight + 12) + cardHeight
    };
    FillSolid(dc, card, RGB(8, 18, 10));
    DrawRectOutline(dc, card, ResolveColor(ColorRole::Accent));
    DrawTextRect(dc, card, captions[i], i < 2 ? ColorRole::Network : (i == 2 ? ColorRole::Primary : ColorRole::White), smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  RECT downSpark { detailPanel.left + 18, detailPanel.top + 56, detailPanel.right - 18, detailPanel.top + 106 };
  RECT upSpark { detailPanel.left + 18, detailPanel.top + 126, detailPanel.right - 18, detailPanel.top + 176 };
  RECT latencySpark { detailPanel.left + 18, detailPanel.top + 196, detailPanel.right - 18, detailPanel.top + 246 };
  DrawSparkline(dc, downSpark, state_.netHistory, historyMax(state_.netHistory, 8.0), ColorRole::Network);
  DrawSparkline(dc, upSpark, state_.netUploadHistory, historyMax(state_.netUploadHistory, 4.0), ColorRole::Primary);
  DrawSparkline(dc, latencySpark, state_.latencyHistory, historyMax(state_.latencyHistory, 25.0), ColorRole::UserInput);

  DrawTextLine(dc, detailPanel.left + 18, detailPanel.top + 252, detailPanel.right - detailPanel.left - 36, L"DNS estimator: " + std::to_wstring(state_.snapshot.dnsPseudo) + L"/s", ColorRole::Engine, smallFont_.get());
  DrawTextLine(dc, detailPanel.left + 18, detailPanel.top + 282, detailPanel.right - detailPanel.left - 36, L"Tracked process count: " + std::to_wstring(static_cast<int>(state_.snapshot.flows.size())), ColorRole::Dim, smallFont_.get());
  DrawTextLine(dc, detailPanel.left + 18, detailPanel.top + 312, detailPanel.right - detailPanel.left - 36, L"Collector: TCP inventory grouped by owning process", ColorRole::Dim, smallFont_.get());
  DrawTextRect(dc, RECT { detailPanel.left + 18, detailPanel.top + 346, detailPanel.right - 18, detailPanel.bottom - 18 }, L"Charts are stable and non-reactive: traffic, latency and noise do not alter the CRT treatment. Only the data changes, never the display personality.", ColorRole::Dim, smallFont_.get(), DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);

  RECT header { flowPanel.left + 14, flowPanel.top + 46, flowPanel.right - 14, flowPanel.top + 88 };
  FillSolid(dc, header, RGB(8, 18, 10));
  DrawRectOutline(dc, header, ResolveColor(ColorRole::Accent));
  DrawTextRect(dc, RECT { header.left + 10, header.top, header.left + 220, header.bottom }, L"PROCESS", ColorRole::Primary, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  DrawTextRect(dc, RECT { header.left + 230, header.top, header.left + 350, header.bottom }, L"EST.", ColorRole::Primary, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  DrawTextRect(dc, RECT { header.left + 360, header.top, header.right - 110, header.bottom }, L"REMOTE", ColorRole::Primary, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  DrawTextRect(dc, RECT { header.right - 104, header.top, header.right - 12, header.bottom }, L"STATE", ColorRole::Primary, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

  int y = header.bottom;
  const int rowHeight = std::max(36, bodyLineHeight_ + 12);
  for (std::size_t i = 0; i < state_.snapshot.flows.size() && i < 10; ++i) {
    if (y + rowHeight > flowPanel.bottom) break;
    RECT row { header.left, y, header.right, y + rowHeight };
    FillSolid(dc, row, RGB(4, 12, 5));
    DrawRectOutline(dc, row, ResolveColor(ColorRole::Accent));
    const auto& flow = state_.snapshot.flows[i];
    DrawTextLine(dc, row.left + 10, row.top + 6, 200, flow.name, ColorRole::White, smallFont_.get());
    DrawTextLine(dc, row.left + 230, row.top + 6, 110, std::to_wstring(flow.activeConnections), ColorRole::Network, smallFont_.get());
    DrawTextLine(dc, row.left + 360, row.top + 6, static_cast<int>(std::max(0L, row.right - row.left - 490)), flow.remote, ColorRole::Dim, smallFont_.get());
    DrawTextLine(dc, row.right - 104, row.top + 6, 90, flow.state, flow.state == L"ACTIVE" ? ColorRole::Success : ColorRole::Dim, smallFont_.get());
    y += rowHeight;
  }

  std::vector<LogEntry> networkLogs;
  for (const auto& entry : state_.logs) {
    if (entry.domain == L"NETWORK") {
      networkLogs.push_back(entry);
    }
  }
  y = logPanel.top + 52;
  if (networkLogs.empty()) {
    DrawTextRect(dc, RECT { logPanel.left + 16, logPanel.top + 50, logPanel.right - 16, logPanel.bottom - 18 }, L"No network events emitted yet.", ColorRole::Dim, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    return;
  }

  for (std::size_t i = 0; i < networkLogs.size() && i < 6; ++i) {
    DrawTextLine(dc, logPanel.left + 16, y, logPanel.right - logPanel.left - 32, ComposeLogLine(networkLogs[i]), networkLogs[i].color, smallFont_.get());
    y += logLineHeight_ + 6;
  }
}

void MonixApp::DrawScramView(HDC dc, const RECT& clientRect) {
  const RECT outer = ContentRect(clientRect);
  DrawPanel(dc, outer, L"SCRAM", ColorRole::Scram, smallFont_.get());
  DrawTextRect(dc, outer, L"...", ColorRole::Dim, bodyFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

void MonixApp::DrawSettingsView(HDC dc, const RECT& clientRect) {
  using namespace monix::renderer_vk;
  const RECT outer = ContentRect(clientRect);

  const int subTabW = 86;
  const int subTabH = 32;
  const int subTabGap = 4;
  const int subTabY = outer.top;

  RECT generalTab { outer.left, subTabY, outer.left + subTabW, subTabY + subTabH };
  RECT displayTab { outer.left + subTabW + subTabGap, subTabY, outer.left + subTabW * 2 + subTabGap, subTabY + subTabH };
  RECT loggingTab { outer.left + subTabW * 2 + subTabGap * 2, subTabY, outer.left + subTabW * 3 + subTabGap * 2, subTabY + subTabH };
  RECT shadersTab { outer.left + subTabW * 3 + subTabGap * 3, subTabY, outer.left + subTabW * 4 + subTabGap * 3, subTabY + subTabH };
  RECT systemTab { outer.left + subTabW * 4 + subTabGap * 4, subTabY, outer.left + subTabW * 5 + subTabGap * 4, subTabY + subTabH };
  RECT perfTab { outer.left + subTabW * 5 + subTabGap * 5, subTabY, outer.left + subTabW * 6 + subTabGap * 5, subTabY + subTabH };

  const bool showGeneral = state_.shaderBrowser.subTab == SettingsSubTab::General;
  const bool showDisplay = state_.shaderBrowser.subTab == SettingsSubTab::Display;
  const bool showLogging = state_.shaderBrowser.subTab == SettingsSubTab::Logging;
  const bool showShaders = state_.shaderBrowser.subTab == SettingsSubTab::Shaders;
  const bool showSystem = state_.shaderBrowser.subTab == SettingsSubTab::System;
  const bool showPerf = state_.shaderBrowser.subTab == SettingsSubTab::Performance;

  FillSolid(dc, generalTab, showGeneral ? RGB(22, 86, 38) : RGB(8, 12, 8));
  DrawRectOutline(dc, generalTab, ResolveColor(showGeneral ? ColorRole::Primary : ColorRole::Accent));
  DrawTextRect(dc, generalTab, L"GENERAL", showGeneral ? ColorRole::White : ColorRole::Primary, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

  FillSolid(dc, displayTab, showDisplay ? RGB(22, 86, 38) : RGB(8, 12, 8));
  DrawRectOutline(dc, displayTab, ResolveColor(showDisplay ? ColorRole::Primary : ColorRole::Accent));
  DrawTextRect(dc, displayTab, L"DISPLAY", showDisplay ? ColorRole::White : ColorRole::Primary, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

  FillSolid(dc, loggingTab, showLogging ? RGB(22, 86, 38) : RGB(8, 12, 8));
  DrawRectOutline(dc, loggingTab, ResolveColor(showLogging ? ColorRole::Primary : ColorRole::Accent));
  DrawTextRect(dc, loggingTab, L"LOGGING", showLogging ? ColorRole::White : ColorRole::Primary, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

  FillSolid(dc, shadersTab, showShaders ? RGB(22, 86, 38) : RGB(8, 12, 8));
  DrawRectOutline(dc, shadersTab, ResolveColor(showShaders ? ColorRole::Primary : ColorRole::Accent));
  DrawTextRect(dc, shadersTab, L"SHADERS", showShaders ? ColorRole::White : ColorRole::Primary, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

  FillSolid(dc, systemTab, showSystem ? RGB(22, 86, 38) : RGB(8, 12, 8));
  DrawRectOutline(dc, systemTab, ResolveColor(showSystem ? ColorRole::Primary : ColorRole::Accent));
  DrawTextRect(dc, systemTab, L"SYSTEM", showSystem ? ColorRole::White : ColorRole::Primary, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

  FillSolid(dc, perfTab, showPerf ? RGB(22, 86, 38) : RGB(8, 12, 8));
  DrawRectOutline(dc, perfTab, ResolveColor(showPerf ? ColorRole::Primary : ColorRole::Accent));
  DrawTextRect(dc, perfTab, L"PERF", showPerf ? ColorRole::White : ColorRole::Primary, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

  const RECT contentArea { outer.left, outer.top + subTabH + 8, outer.right, outer.bottom };

  if (showGeneral) {
    RECT leftPanel = contentArea;
    leftPanel.right = contentArea.left + static_cast<int>((contentArea.right - contentArea.left) * 0.52);
    RECT rightPanel = contentArea;
    rightPanel.left = leftPanel.right + 14;

    DrawPanel(dc, leftPanel, L"RUNTIME", ColorRole::Security, smallFont_.get());
    DrawPanel(dc, rightPanel, L"UI PREFERENCES", ColorRole::Engine, smallFont_.get());

    const auto rows = BuildSettingActionRects(clientRect);
    state_.selectedSettingIndex = std::clamp(state_.selectedSettingIndex, 0, static_cast<int>(rows.size()) - 1);
    std::size_t cursor = 0;
    const auto drawRows = [&](const auto& settings, ColorRole accent, ColorRole valueColor) {
      for (std::size_t local = 0; local < settings.size() && cursor < rows.size(); ++local, ++cursor) {
        const auto& action = rows[cursor];
        const bool selected = static_cast<int>(cursor) == state_.selectedSettingIndex;
        FillSolid(dc, action.row, selected ? RGB(16, 30, 18) : RGB(7, 12, 8));
        DrawRectOutline(dc, action.row, ResolveColor(selected ? accent : ColorRole::Accent));
        FillSolid(dc, action.decrease, selected ? RGB(18, 34, 18) : RGB(10, 16, 10));
        FillSolid(dc, action.increase, selected ? RGB(18, 34, 18) : RGB(10, 16, 10));
        DrawRectOutline(dc, action.decrease, ResolveColor(accent));
        DrawRectOutline(dc, action.increase, ResolveColor(accent));
        DrawTextRect(dc, action.decrease, L"-", accent, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        DrawTextRect(dc, action.increase, L"+", accent, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        DrawTextLine(dc, action.row.left + 10, action.row.top + 2, action.row.right - action.row.left - 270, SettingLabel(action.id), selected ? ColorRole::White : ColorRole::Dim, smallFont_.get());
        DrawTextRect(dc, action.value, SettingValueText(action.id), valueColor, smallFont_.get(), DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      }
    };

    drawRows(RuntimeSettings(), ColorRole::Security, ColorRole::White);
    drawRows(IntroAnimSettings(), ColorRole::Security, ColorRole::White);
    drawRows(GeneralExtendedSettings(), ColorRole::Engine, ColorRole::White);

  } else if (showDisplay) {
    RECT leftPanel = contentArea;
    leftPanel.right = contentArea.left + static_cast<int>((contentArea.right - contentArea.left) * 0.50);
    RECT rightTop = contentArea;
    rightTop.left = leftPanel.right + 14;
    rightTop.bottom = contentArea.top + std::max(220, static_cast<int>((contentArea.bottom - contentArea.top) * 0.30));
    RECT rightMid = contentArea;
    rightMid.left = leftPanel.right + 14;
    rightMid.top = rightTop.bottom + 14;
    rightMid.bottom = rightTop.bottom + 14 + std::max(120, static_cast<int>((contentArea.bottom - contentArea.top) * 0.16));
    RECT rightMid2 = contentArea;
    rightMid2.left = leftPanel.right + 14;
    rightMid2.top = rightMid.bottom + 14;
    rightMid2.bottom = rightMid.bottom + 14 + std::max(100, static_cast<int>((contentArea.bottom - contentArea.top) * 0.14));
    RECT rightBottom = contentArea;
    rightBottom.left = leftPanel.right + 14;
    rightBottom.top = rightMid2.bottom + 14;
    RECT rightBottom2 = contentArea;
    rightBottom2.left = leftPanel.right + 14;
    rightBottom2.top = rightBottom.bottom + 14;

    DrawPanel(dc, rightBottom2, L"BORDER OVERLAY", ColorRole::Engine, smallFont_.get());

    const auto rows = BuildSettingActionRects(clientRect);
    state_.selectedSettingIndex = std::clamp(state_.selectedSettingIndex, 0, static_cast<int>(rows.size()) - 1);
    std::size_t cursor = 0;
    const auto drawRows = [&](const auto& settings, ColorRole accent, ColorRole valueColor) {
      for (std::size_t local = 0; local < settings.size() && cursor < rows.size(); ++local, ++cursor) {
        const auto& action = rows[cursor];
        const bool selected = static_cast<int>(cursor) == state_.selectedSettingIndex;
        FillSolid(dc, action.row, selected ? RGB(16, 30, 18) : RGB(7, 12, 8));
        DrawRectOutline(dc, action.row, ResolveColor(selected ? accent : ColorRole::Accent));
        FillSolid(dc, action.decrease, selected ? RGB(18, 34, 18) : RGB(10, 16, 10));
        FillSolid(dc, action.increase, selected ? RGB(18, 34, 18) : RGB(10, 16, 10));
        DrawRectOutline(dc, action.decrease, ResolveColor(accent));
        DrawRectOutline(dc, action.increase, ResolveColor(accent));
        DrawTextRect(dc, action.decrease, L"-", accent, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        DrawTextRect(dc, action.increase, L"+", accent, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        DrawTextLine(dc, action.row.left + 10, action.row.top + 2, action.row.right - action.row.left - 270, SettingLabel(action.id), selected ? ColorRole::White : ColorRole::Dim, smallFont_.get());
        DrawTextRect(dc, action.value, SettingValueText(action.id), valueColor, smallFont_.get(), DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      }
    };

    drawRows(BorderSettings(), ColorRole::Engine, ColorRole::Engine);

  } else if (showLogging) {
    RECT leftPanel = contentArea;
    leftPanel.right = contentArea.left + static_cast<int>((contentArea.right - contentArea.left) * 0.52);
    RECT rightPanel = contentArea;
    rightPanel.left = leftPanel.right + 14;

    DrawPanel(dc, leftPanel, L"LOGGING CONFIGURATION", ColorRole::Engine, smallFont_.get());
    DrawPanel(dc, rightPanel, L"LOG OUTPUT INFO", ColorRole::Accent, smallFont_.get());

    const auto rows = BuildSettingActionRects(clientRect);
    state_.selectedSettingIndex = std::clamp(state_.selectedSettingIndex, 0, static_cast<int>(rows.size()) - 1);
    std::size_t cursor = 0;
    const auto drawRows = [&](const auto& settings, ColorRole accent, ColorRole valueColor) {
      for (std::size_t local = 0; local < settings.size() && cursor < rows.size(); ++local, ++cursor) {
        const auto& action = rows[cursor];
        const bool selected = static_cast<int>(cursor) == state_.selectedSettingIndex;
        FillSolid(dc, action.row, selected ? RGB(16, 30, 18) : RGB(7, 12, 8));
        DrawRectOutline(dc, action.row, ResolveColor(selected ? accent : ColorRole::Accent));
        FillSolid(dc, action.decrease, selected ? RGB(18, 34, 18) : RGB(10, 16, 10));
        FillSolid(dc, action.increase, selected ? RGB(18, 34, 18) : RGB(10, 16, 10));
        DrawRectOutline(dc, action.decrease, ResolveColor(accent));
        DrawRectOutline(dc, action.increase, ResolveColor(accent));
        DrawTextRect(dc, action.decrease, L"-", accent, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        DrawTextRect(dc, action.increase, L"+", accent, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        DrawTextLine(dc, action.row.left + 10, action.row.top + 2, action.row.right - action.row.left - 270, SettingLabel(action.id), selected ? ColorRole::White : ColorRole::Dim, smallFont_.get());
        DrawTextRect(dc, action.value, SettingValueText(action.id), valueColor, smallFont_.get(), DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      }
    };

    drawRows(LoggingSettings(), ColorRole::Engine, ColorRole::Engine);

    const std::wstring logInfo =
      L"Log buffer: " + std::to_wstring(config_.logBufferSize) + L" entries\n"
      L"Visible lines: " + std::to_wstring(config_.logVisibleLines) + L"\n"
      L"Flush interval: " + std::to_wstring(config_.logFlushIntervalMs) + L" ms\n"
      L"Retention: " + std::to_wstring(config_.logRetentionDays) + L" days\n"
      L"Deduplication: " + std::wstring(config_.logDeduplicate ? L"ON" : L"OFF") + L"\n"
      L"Format: " + std::wstring(config_.logJsonEnabled ? L"JSON Lines" : L"Plain text") + L"\n"
      L"Live logs: " + std::wstring(config_.pauseLiveLogs ? L"PAUSED" : L"STREAMING") + L"\n\n"
      L"Log files rotate daily and are compressed\n"
      L"after the configured retention period.";
    DrawTextRect(dc, RECT { rightPanel.left + 18, rightPanel.top + 56, rightPanel.right - 18, rightPanel.bottom - 18 }, logInfo, ColorRole::Primary, smallFont_.get(), DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
  } else if (showShaders) {
    const int listW = static_cast<int>((contentArea.right - contentArea.left) * 0.50);

    RECT filterBar = contentArea;
    filterBar.bottom = filterBar.top + 34;

    RECT listPanel = contentArea;
    listPanel.top = filterBar.bottom + 6;
    listPanel.right = contentArea.left + listW;

    RECT detailPanel = contentArea;
    detailPanel.left = listPanel.right + 14;
    detailPanel.top = filterBar.bottom + 6;

    const int filterBtnW = 80;
    const int filterBtnH = 26;
    const int filterGap = 8;
    int fx = contentArea.left + 14;

    auto drawFilterTab = [&](const wchar_t* label, ShaderLanguageFilter tabFilter) {
      RECT btn { fx, filterBar.top + 4, fx + filterBtnW, filterBar.top + 4 + filterBtnH };
      const bool active = state_.shaderBrowser.filter == tabFilter;
      FillSolid(dc, btn, active ? RGB(22, 86, 38) : RGB(8, 12, 8));
      DrawRectOutline(dc, btn, ResolveColor(active ? ColorRole::Primary : ColorRole::Accent));
      DrawTextRect(dc, btn, label, active ? ColorRole::White : ColorRole::Primary, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      fx += filterBtnW + filterGap;
    };

    drawFilterTab(L"GLSL", ShaderLanguageFilter::GLSL);
    drawFilterTab(L"SLANG", ShaderLanguageFilter::Slang);
    drawFilterTab(L"PRESET", ShaderLanguageFilter::Preset);

    RECT favBtn { fx, filterBar.top + 4, fx + filterBtnW + 20, filterBar.top + 4 + filterBtnH };
    FillSolid(dc, favBtn, state_.shaderShowFavoritesOnly ? RGB(22, 86, 38) : RGB(8, 12, 8));
    DrawRectOutline(dc, favBtn, ResolveColor(state_.shaderShowFavoritesOnly ? ColorRole::Warning : ColorRole::Accent));
    DrawTextRect(dc, favBtn, L"\x2605 Favorites", state_.shaderShowFavoritesOnly ? ColorRole::Warning : ColorRole::Dim, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    fx += filterBtnW + 20 + filterGap;

    RECT searchBox { fx, filterBar.top + 4, contentArea.left + listW - 14, filterBar.top + 4 + filterBtnH };
    FillSolid(dc, searchBox, state_.shaderSearchFocused ? RGB(12, 18, 12) : RGB(7, 12, 8));
    DrawRectOutline(dc, searchBox, ResolveColor(state_.shaderSearchFocused ? ColorRole::Primary : ColorRole::Accent));
    std::wstring searchText = state_.shaderSearchText.empty() && !state_.shaderSearchFocused
      ? L"Search shaders..." : state_.shaderSearchText;
    if (state_.shaderSearchFocused) searchText += L"_";
    DrawTextRect(dc, searchBox, searchText, state_.shaderSearchText.empty() ? ColorRole::Dim : ColorRole::White, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_EDITCONTROL);

    DrawPanel(dc, listPanel, L"SHADER LIBRARY", ColorRole::Security, smallFont_.get());
    DrawPanel(dc, detailPanel, L"SHADER DETAIL", ColorRole::Primary, smallFont_.get());

    const int rowH = std::max(26, smallLineHeight_ + 4);
    const int innerPad = 18;

    const auto categories = shaderBrowserPanel_ ? shaderBrowserPanel_->categoryGroups() : std::vector<monix::renderer_vk::ShaderCategoryGroup>{};

    int y = listPanel.top + 48;
    int globalRow = 0;

    for (const auto& cat : categories) {
      if (y + rowH > listPanel.bottom - 50) break;

      RECT catRect { listPanel.left + innerPad, y, listPanel.right - innerPad, y + rowH };
      FillSolid(dc, catRect, RGB(10, 18, 12));
      const std::wstring catLabel = L"\x25BC " + Utf8ToWide(cat.name);
      DrawTextLine(dc, catRect.left + 6, catRect.top + 2, catRect.right - catRect.left - 12, catLabel, ColorRole::Dim, smallFont_.get());
      y += rowH + 2;

      for (const size_t libIdx : cat.entryIndices) {
        if (globalRow >= state_.shaderBrowser.scrollOffset) {
          if (y + rowH > listPanel.bottom - 50) break;

          const bool selected = globalRow == state_.shaderBrowser.selectedShaderIndex;
          RECT rowRect { listPanel.left + innerPad + 12, y, listPanel.right - innerPad, y + rowH };
          FillSolid(dc, rowRect, selected ? RGB(16, 30, 18) : RGB(7, 12, 8));
          DrawRectOutline(dc, rowRect, ResolveColor(selected ? ColorRole::Primary : ColorRole::Accent));

          const auto* entry = shaderLibrary_ ? shaderLibrary_->entry(libIdx) : nullptr;
          if (entry) {
            const std::wstring indicator = [s = entry->status]() -> std::wstring {
              switch (s) {
              case monix::renderer_vk::ShaderEntryStatus::Unknown:   return L"\x25CB";
              case monix::renderer_vk::ShaderEntryStatus::Pending:   return L"\x25CB";
              case monix::renderer_vk::ShaderEntryStatus::Compiling: return L"\x25CF";
              case monix::renderer_vk::ShaderEntryStatus::Compiled:  return L"\x25CF";
              case monix::renderer_vk::ShaderEntryStatus::Active:    return L"\x25D4";
              case monix::renderer_vk::ShaderEntryStatus::Error:     return L"\x25CF";
              }
              return L"\x25CB";
            }();
            const ColorRole indicatorColor = [s = entry->status]() -> ColorRole {
              switch (s) {
              case monix::renderer_vk::ShaderEntryStatus::Unknown:   return ColorRole::Dim;
              case monix::renderer_vk::ShaderEntryStatus::Pending:   return ColorRole::Dim;
              case monix::renderer_vk::ShaderEntryStatus::Compiling: return ColorRole::Warning;
              case monix::renderer_vk::ShaderEntryStatus::Compiled:  return ColorRole::Success;
              case monix::renderer_vk::ShaderEntryStatus::Active:    return ColorRole::Primary;
              case monix::renderer_vk::ShaderEntryStatus::Error:     return ColorRole::Error;
              }
              return ColorRole::Dim;
            }();

            DrawTextLine(dc, rowRect.left + 6, rowRect.top + 2, 20, indicator, indicatorColor, smallFont_.get());
            DrawTextLine(dc, rowRect.left + 28, rowRect.top + 2, rowRect.right - rowRect.left - 56, Utf8ToWide(entry->name), selected ? ColorRole::White : ColorRole::Dim, smallFont_.get());
            if (shaderBrowserPanel_ && shaderBrowserPanel_->isFavorite(libIdx)) {
              DrawTextLine(dc, rowRect.right - 24, rowRect.top + 2, 18, L"\x2605", ColorRole::Warning, smallFont_.get());
            }
          }
          y += rowH + 2;
        }
        ++globalRow;
      }
    }

    RECT actionBar { listPanel.left, listPanel.bottom - 42, listPanel.right, listPanel.bottom - 8 };
    FillSolid(dc, actionBar, RGB(10, 14, 10));

    const int actionBtnW = 76;
    const int actionBtnH = 28;
    const int actionGap = 6;
    int abx = actionBar.left + innerPad;

    auto drawActionBtn = [&](const wchar_t* label) {
      RECT btn { abx, actionBar.top + 2, abx + actionBtnW, actionBar.top + 2 + actionBtnH };
      FillSolid(dc, btn, RGB(22, 86, 38));
      DrawRectOutline(dc, btn, ResolveColor(ColorRole::Primary));
      DrawTextRect(dc, btn, label, ColorRole::White, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      abx += actionBtnW + actionGap;
    };

    drawActionBtn(L"IMPORT");
    drawActionBtn(L"DELETE");
    drawActionBtn(L"REFRESH");
    drawActionBtn(L"OPEN");

    const auto summary = shaderBrowserPanel_ ? shaderBrowserPanel_->statusSummary() : std::string();

    RECT summaryBar { listPanel.left + innerPad, actionBar.top - 20, listPanel.right - innerPad, actionBar.top - 2 };
    DrawTextLine(dc, summaryBar.left, summaryBar.top, summaryBar.right - summaryBar.left, Utf8ToWide(summary), ColorRole::Dim, smallFont_.get());

    if (shaderBrowserPanel_ && shaderBrowserPanel_->hasSelection()) {
      const auto detail = shaderBrowserPanel_->detailInfo();
      int dy = detailPanel.top + 56;
      const int labelW = 130;
      const int lineH = smallLineHeight_ + 2;

      auto drawDetailLine = [&](const wchar_t* label, const std::wstring& value) {
        if (dy + lineH > detailPanel.bottom - 180) return;
        DrawTextLine(dc, detailPanel.left + 18, dy, labelW, label, ColorRole::Dim, smallFont_.get());
        DrawTextLine(dc, detailPanel.left + 18 + labelW, dy, detailPanel.right - detailPanel.left - 36 - labelW, value, ColorRole::White, smallFont_.get());
        dy += lineH;
      };

      auto drawPerfLine = [&](const wchar_t* label, double ms) {
        if (dy + lineH > detailPanel.bottom - 180) return;
        DrawTextLine(dc, detailPanel.left + 18, dy, labelW, label, ColorRole::Dim, smallFont_.get());
        std::wstring val = (ms > 0.0) ? (std::to_wstring(ms).substr(0, 6) + L" ms") : L"N/A";
        DrawTextLine(dc, detailPanel.left + 18 + labelW, dy, detailPanel.right - detailPanel.left - 36 - labelW, val, ColorRole::White, smallFont_.get());
        dy += lineH;
      };

      drawDetailLine(L"Name:", Utf8ToWide(detail.name));
      drawDetailLine(L"Path:", Utf8ToWide(detail.path));
      drawDetailLine(L"Language:", Utf8ToWide(detail.language));
      drawDetailLine(L"Category:", Utf8ToWide(detail.category));
      drawDetailLine(L"Extension:", Utf8ToWide(detail.extension));
      drawDetailLine(L"Status:", Utf8ToWide(shaderEntryStatusName(detail.status)));
      drawDetailLine(L"Source:", detail.isActive ? L"Active" : L"Inactive");
      drawDetailLine(L"Hash:", std::to_wstring(detail.contentHash));
      drawDetailLine(L"File Size:", std::to_wstring(detail.fileSize) + L" bytes");
      drawDetailLine(L"Active:", detail.isActive ? L"Yes" : L"No");
      drawDetailLine(L"Compiled:", detail.hasCompiledModule ? L"Yes" : L"No");
      drawDetailLine(L"SPIR-V:", detail.spirvSizeBytes > 0 ? (std::to_wstring(detail.spirvSizeBytes) + L" bytes") : L"N/A");
      drawDetailLine(L"Cache:", detail.lastCacheStatus.empty() ? L"N/A" : Utf8ToWide(detail.lastCacheStatus));

      dy += 6;
      DrawTextLine(dc, detailPanel.left + 18, dy, detailPanel.right - detailPanel.left - 36, L"PERFORMANCE", ColorRole::Security, smallFont_.get());
      dy += lineH;
      drawPerfLine(L"Compile:", detail.compileDurationMs);
      drawPerfLine(L"Validation:", detail.validationDurationMs);
      drawPerfLine(L"Pipeline:", detail.pipelineDurationMs);
      drawPerfLine(L"Total:", detail.totalActivationMs);

      RECT loadBtn { detailPanel.left + 18, detailPanel.bottom - 52, detailPanel.left + 120, detailPanel.bottom - 22 };
      RECT reloadBtn { detailPanel.left + 130, detailPanel.bottom - 52, detailPanel.left + 240, detailPanel.bottom - 22 };
      FillSolid(dc, loadBtn, RGB(22, 86, 38));
      DrawRectOutline(dc, loadBtn, ResolveColor(ColorRole::Primary));
      DrawTextRect(dc, loadBtn, L"LOAD", ColorRole::White, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      FillSolid(dc, reloadBtn, RGB(22, 86, 38));
      DrawRectOutline(dc, reloadBtn, ResolveColor(ColorRole::Primary));
      DrawTextRect(dc, reloadBtn, L"RELOAD", ColorRole::White, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

      if (!detail.firstError.empty()) {
        RECT errPanel { detailPanel.left, detailPanel.bottom - 280, detailPanel.right, detailPanel.bottom - 180 };
        DrawPanel(dc, errPanel, L"ERROR", ColorRole::Error, smallFont_.get());
        int ey = errPanel.top + 56;
        const int errPad = 18;
        DrawTextLine(dc, errPanel.left + errPad, ey, errPanel.right - errPanel.left - errPad * 2, Utf8ToWide(detail.firstError), ColorRole::Error, smallFont_.get());
      }
    } else {
      DrawTextLine(dc, detailPanel.left + 18, detailPanel.top + 56, detailPanel.right - detailPanel.left - 36, L"Select a shader to view details.", ColorRole::Dim, smallFont_.get());

      RECT loadBtn { detailPanel.left + 18, detailPanel.bottom - 52, detailPanel.left + 120, detailPanel.bottom - 22 };
      RECT reloadBtn { detailPanel.left + 130, detailPanel.bottom - 52, detailPanel.left + 240, detailPanel.bottom - 22 };
      FillSolid(dc, loadBtn, RGB(12, 20, 12));
      DrawRectOutline(dc, loadBtn, ResolveColor(ColorRole::Accent));
      DrawTextRect(dc, loadBtn, L"LOAD", ColorRole::Dim, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      FillSolid(dc, reloadBtn, RGB(12, 20, 12));
      DrawRectOutline(dc, reloadBtn, ResolveColor(ColorRole::Accent));
      DrawTextRect(dc, reloadBtn, L"RELOAD", ColorRole::Dim, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    RECT cachePanel { detailPanel.left, detailPanel.bottom - 170, detailPanel.right, detailPanel.bottom - 58 };
    {
      DrawPanel(dc, cachePanel, L"CACHE / DIAGNOSTICS", ColorRole::Engine, smallFont_.get());
      int cy = cachePanel.top + 56;
      const int cLabelW = 110;
      const int cLineH = smallLineHeight_ + 2;

      if (shaderBrowserPanel_) {
        auto cs = shaderBrowserPanel_->cacheStats();
        auto drawCacheLine = [&](const wchar_t* label, const std::wstring& value) {
          if (cy + cLineH > cachePanel.bottom - 8) return;
          DrawTextLine(dc, cachePanel.left + 18, cy, cLabelW, label, ColorRole::Dim, smallFont_.get());
          DrawTextLine(dc, cachePanel.left + 18 + cLabelW, cy, cachePanel.right - cachePanel.left - 36 - cLabelW, value, ColorRole::White, smallFont_.get());
          cy += cLineH;
        };

        drawCacheLine(L"Hits:", std::to_wstring(cs.hits));
        drawCacheLine(L"Misses:", std::to_wstring(cs.misses));
        double rate = (cs.hits + cs.misses) > 0 ? (100.0 * cs.hits / (cs.hits + cs.misses)) : 0.0;
        drawCacheLine(L"Hit Rate:", (std::to_wstring(rate).substr(0, 5) + L"%"));
        drawCacheLine(L"Corrupted:", std::to_wstring(cs.corrupted));
        drawCacheLine(L"Entries:", std::to_wstring(cs.totalEntries));
        double mb = cs.totalSizeBytes / (1024.0 * 1024.0);
        drawCacheLine(L"Size:", (std::to_wstring(mb).substr(0, 6) + L" MB"));
        double limMB = cs.memoryLimitBytes / (1024.0 * 1024.0);
        drawCacheLine(L"Limit:", (std::to_wstring(limMB).substr(0, 6) + L" MB"));

        cy += 4;
        auto diag = shaderBrowserPanel_->rendererDiagnostics();
        drawCacheLine(L"GPU:", diag.gpuVendor.empty() ? L"N/A" : Utf8ToWide(diag.gpuVendor));
        drawCacheLine(L"Renderer:", diag.gpuRenderer.empty() ? L"N/A" : Utf8ToWide(diag.gpuRenderer));
        drawCacheLine(L"API:", diag.apiVersion.empty() ? L"N/A" : Utf8ToWide(diag.apiVersion));
        drawCacheLine(L"Validation:", diag.validationEnabled ? L"Enabled" : L"Disabled");
      }
    }

    auto hre = shaderBrowserPanel_ ? shaderBrowserPanel_->lastHotReloadEvent() : monix::renderer_vk::ShaderBrowserPanel::HotReloadEvent{};
    if (hre.active) {
      RECT hotRect { contentArea.left + 14, contentArea.bottom - 24, contentArea.left + 250, contentArea.bottom - 4 };
      const bool ok = hre.status == "Active" || hre.status == "Compiled";
      DrawTextLine(dc, hotRect.left, hotRect.top, hotRect.right - hotRect.left,
        ok ? L"RELOADED" : L"RELOAD FAILED", ok ? ColorRole::Success : ColorRole::Error, smallFont_.get());
    }

    const auto& errHist = shaderBrowserPanel_ ? shaderBrowserPanel_->errorHistory() : std::deque<monix::renderer_vk::ErrorHistoryEntry>{};
    if (!errHist.empty()) {
      RECT histPanel { listPanel.left, listPanel.bottom - 180, listPanel.right, listPanel.bottom - 46 };
      DrawPanel(dc, histPanel, L"ERROR HISTORY", ColorRole::Error, smallFont_.get());
      int hy = histPanel.top + 56;
      const int hLineH = smallLineHeight_ + 2;
      int showCount = std::min(static_cast<int>(errHist.size()), 4);
      for (int i = showCount - 1; i >= 0; --i) {
        if (hy + hLineH > histPanel.bottom - 8) break;
        const auto& e = errHist[i];
        std::wstring line = Utf8ToWide(e.shader) + L" [" + Utf8ToWide(e.stage) + L"] " + Utf8ToWide(e.error);
        DrawTextLine(dc, histPanel.left + 18, hy, histPanel.right - histPanel.left - 36, line, ColorRole::Error, smallFont_.get());
        hy += hLineH;
      }
    }
  } else if (showSystem) {
    RECT leftPanel = contentArea;
    leftPanel.right = contentArea.left + static_cast<int>((contentArea.right - contentArea.left) * 0.50);
    RECT rightTop = contentArea;
    rightTop.left = leftPanel.right + 14;
    rightTop.bottom = contentArea.top + std::max(320, static_cast<int>((contentArea.bottom - contentArea.top) * 0.45));
    RECT rightBottom = contentArea;
    rightBottom.left = leftPanel.right + 14;
    rightBottom.top = rightTop.bottom + 14;

    DrawPanel(dc, leftPanel, L"THEME & APPEARANCE", ColorRole::Primary, smallFont_.get());
    DrawPanel(dc, rightTop, L"WINDOW & SYSTEM", ColorRole::Security, smallFont_.get());
    DrawPanel(dc, rightBottom, L"HOTKEYS", ColorRole::Warning, smallFont_.get());

    const auto rows = BuildSettingActionRects(clientRect);
    state_.selectedSettingIndex = std::clamp(state_.selectedSettingIndex, 0, static_cast<int>(rows.size()) - 1);
    std::size_t cursor = 0;
    const auto drawRows = [&](const auto& settings, ColorRole accent, ColorRole valueColor) {
      for (std::size_t local = 0; local < settings.size() && cursor < rows.size(); ++local, ++cursor) {
        const auto& action = rows[cursor];
        const bool selected = static_cast<int>(cursor) == state_.selectedSettingIndex;
        FillSolid(dc, action.row, selected ? RGB(16, 30, 18) : RGB(7, 12, 8));
        DrawRectOutline(dc, action.row, ResolveColor(selected ? accent : ColorRole::Accent));
        FillSolid(dc, action.decrease, selected ? RGB(18, 34, 18) : RGB(10, 16, 10));
        FillSolid(dc, action.increase, selected ? RGB(18, 34, 18) : RGB(10, 16, 10));
        DrawRectOutline(dc, action.decrease, ResolveColor(accent));
        DrawRectOutline(dc, action.increase, ResolveColor(accent));
        DrawTextRect(dc, action.decrease, L"-", accent, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        DrawTextRect(dc, action.increase, L"+", accent, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        DrawTextLine(dc, action.row.left + 10, action.row.top + 2, action.row.right - action.row.left - 270, SettingLabel(action.id), selected ? ColorRole::White : ColorRole::Dim, smallFont_.get());
        DrawTextRect(dc, action.value, SettingValueText(action.id), valueColor, smallFont_.get(), DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      }
    };

    drawRows(ThemeSettings(), ColorRole::Primary, ColorRole::White);
    drawRows(WindowStartupSettings(), ColorRole::Security, ColorRole::White);
    drawRows(SystemExtendedSettings(), ColorRole::Security, ColorRole::White);
    drawRows(HotkeySettings(), ColorRole::Warning, ColorRole::Warning);
  } else if (showPerf) {
    RECT leftPanel = contentArea;
    leftPanel.right = contentArea.left + static_cast<int>((contentArea.right - contentArea.left) * 0.50);

    DrawPanel(dc, leftPanel, L"PERFORMANCE", ColorRole::Thermal, smallFont_.get());

    const auto rows = BuildSettingActionRects(clientRect);
    state_.selectedSettingIndex = std::clamp(state_.selectedSettingIndex, 0, static_cast<int>(rows.size()) - 1);
    std::size_t cursor = 0;
    const auto drawRows = [&](const auto& settings, ColorRole accent, ColorRole valueColor) {
      for (std::size_t local = 0; local < settings.size() && cursor < rows.size(); ++local, ++cursor) {
        const auto& action = rows[cursor];
        const bool selected = static_cast<int>(cursor) == state_.selectedSettingIndex;
        FillSolid(dc, action.row, selected ? RGB(16, 30, 18) : RGB(7, 12, 8));
        DrawRectOutline(dc, action.row, ResolveColor(selected ? accent : ColorRole::Accent));
        FillSolid(dc, action.decrease, selected ? RGB(18, 34, 18) : RGB(10, 16, 10));
        FillSolid(dc, action.increase, selected ? RGB(18, 34, 18) : RGB(10, 16, 10));
        DrawRectOutline(dc, action.decrease, ResolveColor(accent));
        DrawRectOutline(dc, action.increase, ResolveColor(accent));
        DrawTextRect(dc, action.decrease, L"-", accent, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        DrawTextRect(dc, action.increase, L"+", accent, smallFont_.get(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        DrawTextLine(dc, action.row.left + 10, action.row.top + 2, action.row.right - action.row.left - 270, SettingLabel(action.id), selected ? ColorRole::White : ColorRole::Dim, smallFont_.get());
        DrawTextRect(dc, action.value, SettingValueText(action.id), valueColor, smallFont_.get(), DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      }
    };

    drawRows(PerformanceSettings(), ColorRole::Thermal, ColorRole::Thermal);
  }
}

void MonixApp::DrawTaskContextMenu(HDC dc) const {
  if (!state_.taskMenu.visible) {
    return;
  }

  static const std::array<std::wstring, 9> items {
    L"Inspect process",
    L"Track in S.C.R.A.M",
    L"Copy name and PID",
    L"Set priority HIGH",
    L"Set priority LOW",
    L"Terminate process",
    L"Export logs JSON",
    L"Refresh snapshot",
    L"Open in Explorer"
  };

  FillSolid(dc, state_.taskMenu.rect, RGB(8, 24, 10));
  DrawRectOutline(dc, state_.taskMenu.rect, ResolveColor(ColorRole::Scram));

  for (int i = 0; i < static_cast<int>(items.size()); ++i) {
    RECT itemRect {
      state_.taskMenu.rect.left,
      state_.taskMenu.rect.top + i * kTaskMenuItemHeight,
      state_.taskMenu.rect.right,
      state_.taskMenu.rect.top + (i + 1) * kTaskMenuItemHeight
    };
    if (i == state_.taskMenu.hoverIndex) {
      FillSolid(dc, itemRect, RGB(24, 52, 28));
    }
    DrawRectOutline(dc, itemRect, ResolveColor(ColorRole::Accent));
    DrawTextRect(dc, RECT { itemRect.left + 12, itemRect.top + 2, itemRect.right - 12, itemRect.bottom }, items[i], i == state_.taskMenu.hoverIndex ? ColorRole::White : ColorRole::Primary, smallFont_.get(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }
}

