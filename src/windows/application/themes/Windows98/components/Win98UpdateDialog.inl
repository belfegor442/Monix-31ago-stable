#pragma once
  static void DrawUpdateDialog(HDC dc, const Canvas& c, const monix::UpdateState& us) {
    if (!us.dialogVisible) return;

    RECT overlay = c.rect;
    Fill(dc, overlay, RGB(0, 0, 0));

    const int dlgW = 420;
    const int dlgH = 280;
    int dlgX = c.rect.left + static_cast<int>((c.rect.right - c.rect.left - dlgW * c.scale) / 2);
    int dlgY = c.rect.top + static_cast<int>((c.rect.bottom - c.rect.top - dlgH * c.scale) / 2);
    RECT dlg = { dlgX, dlgY, dlgX + static_cast<int>(dlgW * c.scale), dlgY + static_cast<int>(dlgH * c.scale) };

    Fill(dc, dlg, kWin98Gray);
    Win98Bevel(dc, dlg, false);

    RECT titleBar = { dlg.left, dlg.top, dlg.right, dlg.top + static_cast<int>(22 * c.scale) };
    if (c.assets->windowHeader) {
      BlitAsset(dc, c.assets->windowHeader, titleBar, 0, 0, 48, 27);
    } else {
      Fill(dc, titleBar, kWin98TitleBlue);
    }
    Text(dc, titleBar, L"  Monix Update", c.fonts->menuFont, kWin98White, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    RECT closeBtn = { dlg.right - static_cast<int>(20 * c.scale), dlg.top + static_cast<int>(2 * c.scale),
                      dlg.right - static_cast<int>(4 * c.scale), dlg.top + static_cast<int>(20 * c.scale) };
    if (c.assets->buttonNormal) {
      BlitAsset(dc, c.assets->buttonNormal, closeBtn);
    } else {
      Fill(dc, closeBtn, kWin98ButtonFace);
      Win98Bevel(dc, closeBtn, false);
    }
    Text(dc, closeBtn, L"X", c.fonts->smallFont, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    int cy = dlg.top + static_cast<int>(34 * c.scale);
    int innerX = dlg.left + static_cast<int>(16 * c.scale);
    int innerW = dlgW - 32;

    if (us.installing) {
      const std::wstring status = us.installStatus.empty() ? L"Downloading update..." : us.installStatus;
      Text(dc, R(c, 0, cy, dlgW, 20), status, c.fonts->menuFont, kWin98Navy, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      cy += static_cast<int>(28 * c.scale);

      RECT pb = { innerX, cy, innerX + static_cast<int>(innerW * c.scale), cy + static_cast<int>(16 * c.scale) };
      Fill(dc, pb, kWin98White);
      Win98Bevel(dc, pb, true);
      const int segs = 30;
      const int pad = S(c, 3);
      const int gap = S(c, 1);
      int rawSegW = ((pb.right - pb.left) - pad * 2 - gap * (segs - 1)) / segs;
      if (rawSegW < 2) rawSegW = 2;
      const int segW = rawSegW;
      const int trackL = pb.left + pad;
      const int segT = pb.top + S(c, 2);
      const int segB = pb.bottom - S(c, 2);
      const int shift = static_cast<int>(GetTickCount() / 40) % (segs + 12);
      for (int i = 0; i < segs; ++i) {
        const bool on = (i >= shift - 12 && i < shift) || (i + segs >= shift - 12 && i + segs < shift);
        if (!on) continue;
        RECT seg = { trackL + i * (segW + gap), segT, trackL + i * (segW + gap) + segW, segB };
        if (c.assets->progressFill) {
          BlitAsset(dc, c.assets->progressFill, seg);
        } else {
          Fill(dc, seg, kWin98Navy);
        }
      }
      cy += static_cast<int>(24 * c.scale);
      Text(dc, R(c, 0, cy, dlgW, 20), L"Monix will restart automatically when it finishes.", c.fonts->smallFont, kWin98DarkGray, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    } else if (us.checking) {
      Text(dc, R(c, 0, cy, dlgW, 20), L"Checking for updates...", c.fonts->smallFont, kWin98Black, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      cy += static_cast<int>(30 * c.scale);
    } else if (us.updateAvailable) {
      Text(dc, R(c, 0, cy, dlgW, 20), L"A new version is available!", c.fonts->menuFont, kWin98Navy, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      cy += static_cast<int>(28 * c.scale);

      Text(dc, R(c, 0, cy, dlgW, 20), L"You are running: " + us.currentVersion, c.fonts->smallFont, kWin98DarkGray, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      cy += static_cast<int>(18 * c.scale);
      Text(dc, R(c, 0, cy, dlgW, 20), L"Latest version:  " + us.latestVersion, c.fonts->smallFont, kWin98BrightGreen, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      cy += static_cast<int>(24 * c.scale);

      RECT notesBg = { innerX, cy, innerX + static_cast<int>(innerW * c.scale), cy + static_cast<int>(80 * c.scale) };
      Fill(dc, notesBg, kWin98White);
      Win98Bevel(dc, notesBg, true);
      if (!us.releaseNotes.empty()) {
        RECT notesText = { notesBg.left + static_cast<int>(6 * c.scale), notesBg.top + static_cast<int>(4 * c.scale),
                           notesBg.right - static_cast<int>(6 * c.scale), notesBg.bottom - static_cast<int>(4 * c.scale) };
        Text(dc, notesText, us.releaseNotes, c.fonts->smallFont, kWin98Black, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
      } else {
        Text(dc, notesBg, L"No release notes.", c.fonts->smallFont, kWin98DarkGray, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      }
    } else if (!us.checkError.empty()) {
      Text(dc, R(c, 0, cy, dlgW, 20), us.checkError, c.fonts->menuFont, kWin98Red, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      cy += static_cast<int>(24 * c.scale);
      Text(dc, R(c, 0, cy, dlgW, 20), L"Version: " + us.currentVersion, c.fonts->smallFont, kWin98DarkGray, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    } else {
      Text(dc, R(c, 0, cy, dlgW, 20), L"You are running the latest version!", c.fonts->menuFont, kWin98BrightGreen, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      cy += static_cast<int>(24 * c.scale);
      Text(dc, R(c, 0, cy, dlgW, 20), L"Version: " + us.currentVersion, c.fonts->smallFont, kWin98DarkGray, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    const int btnW = 90;
    const int btnH = 24;
    int btnY = dlg.bottom - static_cast<int>(38 * c.scale);

    auto DrawDialogButton = [&](const RECT& b, int hoverIdx) -> bool {
      const Gdiplus::Bitmap* img = (us.hoverButton == hoverIdx) ? c.assets->buttonFocus : c.assets->buttonNormal;
      if (img) {
        BlitAsset(dc, img, b);
        return true;
      }
      return false;
    };

    if (us.installing) {
    } else if (us.updateAvailable) {
      int okX = dlg.left + static_cast<int>((dlgW / 2 - btnW - 10) * c.scale);
      RECT okBtn = { okX, btnY, okX + static_cast<int>(btnW * c.scale), btnY + static_cast<int>(btnH * c.scale) };
      const bool okAsset = DrawDialogButton(okBtn, 0);
      if (!okAsset) {
        Fill(dc, okBtn, us.hoverButton == 0 ? kWin98Highlight : kWin98ButtonFace);
        Win98Bevel(dc, okBtn, false);
      }
      const COLORREF okText = okAsset ? kWin98Black
          : (us.hoverButton == 0 ? kWin98HighlightText : kWin98Black);
      Text(dc, okBtn, L"Download", c.fonts->smallFont, okText, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

      int cxBtn = okX + static_cast<int>((btnW + 20) * c.scale);
      RECT cancelBtn = { cxBtn, btnY, cxBtn + static_cast<int>(btnW * c.scale), btnY + static_cast<int>(btnH * c.scale) };
      const bool cancelAsset = DrawDialogButton(cancelBtn, 1);
      if (!cancelAsset) {
        Fill(dc, cancelBtn, us.hoverButton == 1 ? kWin98Highlight : kWin98ButtonFace);
        Win98Bevel(dc, cancelBtn, false);
      }
      const COLORREF cancelText = cancelAsset ? kWin98Black
          : (us.hoverButton == 1 ? kWin98HighlightText : kWin98Black);
      Text(dc, cancelBtn, L"Cancel", c.fonts->smallFont, cancelText, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    } else {
      int okX = dlg.left + static_cast<int>((dlgW / 2 - btnW / 2) * c.scale);
      RECT okBtn = { okX, btnY, okX + static_cast<int>(btnW * c.scale), btnY + static_cast<int>(btnH * c.scale) };
      const bool okAsset = DrawDialogButton(okBtn, 0);
      if (!okAsset) {
        Fill(dc, okBtn, us.hoverButton == 0 ? kWin98Highlight : kWin98ButtonFace);
        Win98Bevel(dc, okBtn, false);
      }
      const COLORREF okText = okAsset ? kWin98Black
          : (us.hoverButton == 0 ? kWin98HighlightText : kWin98Black);
      Text(dc, okBtn, L"OK", c.fonts->smallFont, okText, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
  }

  static bool HitTestUpdateDialog(const Canvas& c, const monix::UpdateState& us, POINT clientPt, int& result) {
    if (!us.dialogVisible) return false;
    if (us.installing) return false;

    const int dlgW = 420;
    const int dlgH = 280;
    int dlgX = c.rect.left + static_cast<int>((c.rect.right - c.rect.left - dlgW * c.scale) / 2);
    int dlgY = c.rect.top + static_cast<int>((c.rect.bottom - c.rect.top - dlgH * c.scale) / 2);
    RECT dlg = { dlgX, dlgY, dlgX + static_cast<int>(dlgW * c.scale), dlgY + static_cast<int>(dlgH * c.scale) };

    RECT closeBtn = { dlg.right - static_cast<int>(20 * c.scale), dlg.top + static_cast<int>(2 * c.scale),
                      dlg.right - static_cast<int>(4 * c.scale), dlg.top + static_cast<int>(20 * c.scale) };
    if (PtInRect(&closeBtn, clientPt)) { result = -1; return true; }

    const int btnW = 90;
    const int btnH = 24;
    int btnY = dlg.bottom - static_cast<int>(38 * c.scale);

    if (us.updateAvailable) {
      int okX = dlg.left + static_cast<int>((dlgW / 2 - btnW - 10) * c.scale);
      RECT okBtn = { okX, btnY, okX + static_cast<int>(btnW * c.scale), btnY + static_cast<int>(btnH * c.scale) };
      if (PtInRect(&okBtn, clientPt)) { result = 0; return true; }

      int cxBtn = okX + static_cast<int>((btnW + 20) * c.scale);
      RECT cancelBtn = { cxBtn, btnY, cxBtn + static_cast<int>(btnW * c.scale), btnY + static_cast<int>(btnH * c.scale) };
      if (PtInRect(&cancelBtn, clientPt)) { result = 1; return true; }
    } else {
      int okX = dlg.left + static_cast<int>((dlgW / 2 - btnW / 2) * c.scale);
      RECT okBtn = { okX, btnY, okX + static_cast<int>(btnW * c.scale), btnY + static_cast<int>(btnH * c.scale) };
      if (PtInRect(&okBtn, clientPt)) { result = 0; return true; }
    }

    return false;
  }

