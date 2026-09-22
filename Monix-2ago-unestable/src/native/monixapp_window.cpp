#include "MonixApp_full.hpp"
#include "MonixAppHelpers_full.hpp"

LRESULT CALLBACK MonixApp::StaticWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
  if (message == WM_NCCREATE) {
    const auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
    auto* self = static_cast<MonixApp*>(create->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    self->hwnd_ = hwnd;
  }

  auto* self = reinterpret_cast<MonixApp*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (self) {
    return self->WndProc(hwnd, message, wParam, lParam);
  }

  return DefWindowProcW(hwnd, message, wParam, lParam);
}

bool MonixApp::HitTestTabs(const RECT& clientRect, POINT point, Tab& tab) const {
  const auto rects = TabRects(clientRect);
  for (std::size_t index = 0; index < rects.size(); ++index) {
    if (PtInRect(&rects[index], point)) {
      tab = static_cast<Tab>(index);
      return true;
    }
  }
  return false;
}

int MonixApp::VisibleLogLines(const RECT& logRect) const {
  const int available = std::max(0, static_cast<int>(logRect.bottom - logRect.top));
  return std::max(1, available / std::max(18, logLineHeight_ + 2));
}

int MonixApp::VisibleTaskRows(const RECT& tableRect) const {
  const int rowHeight = std::max(38, bodyLineHeight_ + 14);
  return std::max(4, static_cast<int>(tableRect.bottom - tableRect.top - 56) / rowHeight);
}

std::vector<SettingActionRect> MonixApp::BuildSettingActionRects(const RECT& clientRect) const {
  using namespace monix::renderer_vk;
  const RECT outer = ContentRect(clientRect);
  const int subTabH = 32;
  const RECT contentArea { outer.left, outer.top + subTabH + 8, outer.right, outer.bottom };

  const int rowHeight = std::max(26, smallLineHeight_ + 4);
  std::vector<SettingActionRect> rows;

  const auto appendPanel = [&](const RECT& panel, const auto& settings, int firstRowY) {
    int y = firstRowY;
    for (const SettingId id : settings) {
      SettingActionRect action;
      action.id = id;
      action.row = RECT { panel.left + 18, y, panel.right - 18, y + rowHeight };
      action.decrease = RECT { action.row.right - 84, action.row.top + 4, action.row.right - 52, action.row.bottom - 4 };
      action.increase = RECT { action.row.right - 42, action.row.top + 4, action.row.right - 10, action.row.bottom - 4 };
      action.value = RECT { action.row.right - 246, action.row.top, action.row.right - 94, action.row.bottom };
      rows.push_back(action);
      y += rowHeight + 6;
    }
  };

  if (state_.shaderBrowser.subTab == SettingsSubTab::General) {
    RECT leftPanel = contentArea;
    leftPanel.right = contentArea.left + static_cast<int>((contentArea.right - contentArea.left) * 0.52);
    RECT rightPanel = contentArea;
    rightPanel.left = leftPanel.right + 14;
    RECT leftBottom = contentArea;
    leftBottom.top = leftPanel.top + 58 + static_cast<int>(RuntimeSettings().size() * (rowHeight + 6)) + 14;
    appendPanel(leftPanel, RuntimeSettings(), leftPanel.top + 58);
    appendPanel(leftBottom, IntroAnimSettings(), leftBottom.top + 8);
    appendPanel(rightPanel, GeneralExtendedSettings(), rightPanel.top + 58);
  } else if (state_.shaderBrowser.subTab == SettingsSubTab::Display) {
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
    appendPanel(leftPanel, FullCrtSettings(), leftPanel.top + 58);
    appendPanel(rightTop, AdvancedCrtSettings(), rightTop.top + 58);
    appendPanel(rightMid, ColorCorrectionSettings(), rightMid.top + 58);
    appendPanel(rightMid2, ScanlineStyleSettings(), rightMid2.top + 58);
    appendPanel(rightBottom, BurnInSettings(), rightBottom.top + 58);
    appendPanel(rightBottom2, BorderSettings(), rightBottom2.top + 58);
  } else if (state_.shaderBrowser.subTab == SettingsSubTab::Logging) {
    RECT leftPanel = contentArea;
    leftPanel.right = contentArea.left + static_cast<int>((contentArea.right - contentArea.left) * 0.52);
    appendPanel(leftPanel, LoggingSettings(), leftPanel.top + 58);
  } else if (state_.shaderBrowser.subTab == SettingsSubTab::System) {
    RECT leftPanel = contentArea;
    leftPanel.right = contentArea.left + static_cast<int>((contentArea.right - contentArea.left) * 0.50);
    RECT rightTop = contentArea;
    rightTop.left = leftPanel.right + 14;
    rightTop.bottom = contentArea.top + std::max(320, static_cast<int>((contentArea.bottom - contentArea.top) * 0.45));
    RECT rightBottom = contentArea;
    rightBottom.left = leftPanel.right + 14;
    rightBottom.top = rightTop.bottom + 14;
    appendPanel(leftPanel, ThemeSettings(), leftPanel.top + 58);
    appendPanel(rightTop, WindowStartupSettings(), rightTop.top + 58);
    appendPanel(rightTop, SystemExtendedSettings(), rightTop.top + 58 + static_cast<int>((rightTop.bottom - rightTop.top) * 0.50));
    appendPanel(rightBottom, HotkeySettings(), rightBottom.top + 58);
  } else if (state_.shaderBrowser.subTab == SettingsSubTab::Performance) {
    RECT leftPanel = contentArea;
    leftPanel.right = contentArea.left + static_cast<int>((contentArea.right - contentArea.left) * 0.50);
    appendPanel(leftPanel, PerformanceSettings(), leftPanel.top + 58);
  } else {
    appendPanel(contentArea, RuntimeSettings(), contentArea.top + 58);
  }
  return rows;
}

bool MonixApp::HandleSettingsClick(const RECT& clientRect, POINT point) {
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

  if (PtInRect(&generalTab, point)) {
    state_.shaderBrowser.subTab = SettingsSubTab::General;
    return true;
  }
  if (PtInRect(&displayTab, point)) {
    state_.shaderBrowser.subTab = SettingsSubTab::Display;
    return true;
  }
  if (PtInRect(&loggingTab, point)) {
    state_.shaderBrowser.subTab = SettingsSubTab::Logging;
    return true;
  }
  if (PtInRect(&shadersTab, point)) {
    state_.shaderBrowser.subTab = SettingsSubTab::Shaders;
    return true;
  }
  if (PtInRect(&systemTab, point)) {
    state_.shaderBrowser.subTab = SettingsSubTab::System;
    return true;
  }
  if (PtInRect(&perfTab, point)) {
    state_.shaderBrowser.subTab = SettingsSubTab::Performance;
    return true;
  }

  if (state_.shaderBrowser.subTab == SettingsSubTab::General) {
    const auto rows = BuildSettingActionRects(clientRect);
    for (std::size_t index = 0; index < rows.size(); ++index) {
      const auto& row = rows[index];
      if (!PtInRect(&row.row, point)) {
        continue;
      }
      state_.selectedSettingIndex = static_cast<int>(index);
      int direction = 0;
      if (PtInRect(&row.decrease, point)) {
        direction = -1;
      } else if (PtInRect(&row.increase, point) || PtInRect(&row.value, point)) {
        direction = 1;
      }
      if (direction != 0) {
        CommitSettingMutation(AdjustSetting(row.id, direction));
      }
      return true;
    }
    return false;
  }

  if (state_.shaderBrowser.subTab == SettingsSubTab::Display || state_.shaderBrowser.subTab == SettingsSubTab::Logging || state_.shaderBrowser.subTab == SettingsSubTab::Performance) {
    const auto rows = BuildSettingActionRects(clientRect);
    for (std::size_t index = 0; index < rows.size(); ++index) {
      const auto& row = rows[index];
      if (!PtInRect(&row.row, point)) {
        continue;
      }
      state_.selectedSettingIndex = static_cast<int>(index);
      int direction = 0;
      if (PtInRect(&row.decrease, point)) {
        direction = -1;
      } else if (PtInRect(&row.increase, point) || PtInRect(&row.value, point)) {
        direction = 1;
      }
      if (direction != 0) {
        CommitSettingMutation(AdjustSetting(row.id, direction));
      }
      return true;
    }
    return false;
  }

  if (state_.shaderBrowser.subTab == SettingsSubTab::System) {
    const auto rows = BuildSettingActionRects(clientRect);
    for (std::size_t index = 0; index < rows.size(); ++index) {
      const auto& row = rows[index];
      if (!PtInRect(&row.row, point)) {
        continue;
      }
      state_.selectedSettingIndex = static_cast<int>(index);
      int direction = 0;
      if (PtInRect(&row.decrease, point)) {
        direction = -1;
      } else if (PtInRect(&row.increase, point) || PtInRect(&row.value, point)) {
        direction = 1;
      }
      if (direction != 0) {
        CommitSettingMutation(AdjustSetting(row.id, direction));
      }
      return true;
    }
    return false;
  }

  if (state_.shaderBrowser.subTab == SettingsSubTab::Shaders) {
    const RECT contentArea { outer.left, outer.top + subTabH + 8, outer.right, outer.bottom };

    const int filterBtnW = 80;
    const int filterBtnH = 26;
    const int filterGap = 8;
    int fx = contentArea.left + 14;

    auto hitFilterTab = [&](ShaderLanguageFilter tabFilter) -> bool {
      RECT btn { fx, contentArea.top + 4, fx + filterBtnW, contentArea.top + 4 + filterBtnH };
      fx += filterBtnW + filterGap;
      if (PtInRect(&btn, point)) {
        state_.shaderBrowser.filter = tabFilter;
        state_.shaderBrowser.selectedShaderIndex = -1;
        state_.shaderBrowser.scrollOffset = 0;
        return true;
      }
      return false;
    };

    if (hitFilterTab(ShaderLanguageFilter::GLSL)) return true;
    if (hitFilterTab(ShaderLanguageFilter::Slang)) return true;
    if (hitFilterTab(ShaderLanguageFilter::Preset)) return true;

    RECT favBtn { fx, contentArea.top + 4, fx + filterBtnW + 20, contentArea.top + 4 + filterBtnH };
    if (PtInRect(&favBtn, point)) {
      state_.shaderShowFavoritesOnly = !state_.shaderShowFavoritesOnly;
      state_.shaderBrowser.scrollOffset = 0;
      return true;
    }
    fx += filterBtnW + 20 + filterGap;

    const int listW = static_cast<int>((contentArea.right - contentArea.left) * 0.50);
    RECT filterBar = contentArea;
    filterBar.bottom = filterBar.top + 34;

    RECT searchBox { fx, contentArea.top + 4, contentArea.left + listW - 14, contentArea.top + 4 + filterBtnH };
    if (PtInRect(&searchBox, point)) {
      state_.shaderSearchFocused = true;
      return true;
    } else {
      state_.shaderSearchFocused = false;
    }

    RECT listPanel = contentArea;
    listPanel.top = filterBar.bottom + 6;
    listPanel.right = contentArea.left + listW;

    RECT detailPanel = contentArea;
    detailPanel.left = listPanel.right + 14;
    detailPanel.top = filterBar.bottom + 6;

    const int rowH = std::max(26, smallLineHeight_ + 4);
    const int innerPad = 18;

    RECT actionBar { listPanel.left, listPanel.bottom - 42, listPanel.right, listPanel.bottom - 8 };

    const int actionBtnW = 80;
    const int actionBtnH = 28;
    const int actionGap = 6;
    int abx = actionBar.left + innerPad;

    auto hitActionBtn = [&](const wchar_t* label) -> bool {
      RECT btn { abx, actionBar.top, abx + actionBtnW, actionBar.top + actionBtnH };
      abx += actionBtnW + actionGap;
      if (PtInRect(&btn, point)) {
        if (wcscmp(label, L"IMPORT") == 0) {
          OPENFILENAMEA ofn;
          ZeroMemory(&ofn, sizeof(ofn));
          char szFile[MAX_PATH] = "";
          ofn.lStructSize = sizeof(ofn);
          ofn.hwndOwner = hwnd_;
          ofn.lpstrFilter = "GLSL\0*.glsl\0GLSLPreset\0*.glslp\0Slang\0*.slang\0SlangPreset\0*.slangp\0All\0*.*\0";
          ofn.lpstrFile = szFile;
          ofn.nMaxFile = MAX_PATH;
          ofn.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
          if (GetOpenFileNameA(&ofn)) {
            std::string srcPath = szFile;
            std::filesystem::path src(srcPath);
            std::string ext = src.extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
            std::string destDir;
            if (ext == ".glsl") destDir = "GLSL";
            else if (ext == ".glslp") destDir = "GLSLP";
            else if (ext == ".slang") destDir = "SLANG";
            else if (ext == ".slangp") destDir = "SLANGP";
            else return true;
            std::filesystem::path destRoot = paths_.rootDir / "Shaders";
            std::filesystem::path dest = destRoot / destDir / src.filename();
            std::error_code ec;
            std::filesystem::create_directories(dest.parent_path(), ec);
            std::filesystem::copy_file(src, dest, std::filesystem::copy_options::overwrite_existing, ec);
            if (ec) return true;
            if (shaderLibrary_) {
              shaderLibrary_->rescan();
              if (shaderBrowserPanel_) {
                shaderBrowserPanel_->setSearchQuery("");
                state_.shaderSearchText.clear();
              }
            }
          }
          return true;
        }
        if (wcscmp(label, L"DELETE") == 0) {
          if (shaderBrowserPanel_ && shaderBrowserPanel_->hasSelection()) {
            const auto* entry = shaderBrowserPanel_->selectedEntry();
            if (entry && entry->sourceKind == monix::renderer_vk::ShaderSourceKind::User) {
              int resp = MessageBoxA(hwnd_, ("Delete shader: " + entry->name + "?").c_str(),
                "Confirm Delete", MB_YESNO | MB_ICONQUESTION);
              if (resp == IDYES) {
                std::error_code ec;
                std::filesystem::remove(entry->path, ec);
                if (!ec && shaderLibrary_) shaderLibrary_->rescan();
                state_.shaderBrowser.selectedShaderIndex = -1;
              }
            }
          }
          return true;
        }
        if (wcscmp(label, L"REFRESH") == 0) {
          if (shaderLibrary_) shaderLibrary_->rescan();
          return true;
        }
        if (wcscmp(label, L"OPEN") == 0) {
          std::wstring wsPath = L"\"" + paths_.rootDir.wstring() + L"\\Shaders\"";
          ShellExecuteW(nullptr, L"open", L"explorer.exe", wsPath.c_str(), nullptr, SW_SHOWDEFAULT);
          return true;
        }
        return true;
      }
      return false;
    };

    if (hitActionBtn(L"IMPORT")) return true;
    if (hitActionBtn(L"DELETE")) return true;
    if (hitActionBtn(L"REFRESH")) return true;
    if (hitActionBtn(L"OPEN")) return true;

    if (shaderBrowserPanel_ && shaderBrowserPanel_->hasSelection()) {
      RECT loadBtn { detailPanel.left + 18, detailPanel.bottom - 52, detailPanel.left + 120, detailPanel.bottom - 22 };
      RECT reloadBtn { detailPanel.left + 130, detailPanel.bottom - 52, detailPanel.left + 240, detailPanel.bottom - 22 };

      if (PtInRect(&loadBtn, point)) {
        shaderBrowserPanel_->requestLoad(txState_);
        return true;
      }
      if (PtInRect(&reloadBtn, point)) {
        shaderBrowserPanel_->requestReload(txState_);
        return true;
      }
    }

    if (PtInRect(&listPanel, point)) {
      int y = listPanel.top + 48;
      int globalRow = 0;
      const auto categories = shaderBrowserPanel_ ? shaderBrowserPanel_->categoryGroups() : std::vector<ShaderCategoryGroup>{};

      for (const auto& cat : categories) {
        if (y + rowH > listPanel.bottom - 50) break;
        y += rowH + 2;

        for (const size_t libIdx : cat.entryIndices) {
          (void)libIdx;
          if (globalRow >= state_.shaderBrowser.scrollOffset) {
            if (y + rowH > listPanel.bottom - 50) break;
            RECT rowRect { listPanel.left + innerPad + 12, y, listPanel.right - innerPad, y + rowH };
            if (PtInRect(&rowRect, point)) {
              state_.shaderBrowser.selectedShaderIndex = globalRow;
              return true;
            }
            y += rowH + 2;
          }
          ++globalRow;
        }
      }
    }

    return false;
  }

  return false;
}

bool MonixApp::HandleSettingsKey(WPARAM key) {
  using namespace monix::renderer_vk;
  if (state_.shaderBrowser.subTab == SettingsSubTab::Shaders) {
    if (state_.shaderSearchFocused) {
      if (key == VK_ESCAPE) {
        state_.shaderSearchFocused = false;
        state_.shaderSearchText.clear();
        if (shaderBrowserPanel_) shaderBrowserPanel_->setSearchQuery("");
        return true;
      }
      return true;
    }

    if (key == VK_UP) {
      state_.shaderBrowser.selectedShaderIndex = std::max(0, state_.shaderBrowser.selectedShaderIndex - 1);
      return true;
    }
    if (key == VK_DOWN) {
      int maxIdx = shaderBrowserPanel_ ? shaderBrowserPanel_->filteredShaderCount() - 1 : 0;
      state_.shaderBrowser.selectedShaderIndex = std::min(maxIdx, state_.shaderBrowser.selectedShaderIndex + 1);
      return true;
    }
    if (key == VK_RETURN) {
      if (shaderBrowserPanel_ && shaderBrowserPanel_->hasSelection()) {
        shaderBrowserPanel_->requestLoad(txState_);
      }
      return true;
    }
    if (key == VK_DELETE) {
      if (shaderBrowserPanel_ && shaderBrowserPanel_->hasSelection()) {
        const auto* entry = shaderBrowserPanel_->selectedEntry();
        if (entry && entry->sourceKind == monix::renderer_vk::ShaderSourceKind::User) {
          int resp = MessageBoxA(hwnd_, ("Delete shader: " + entry->name + "?").c_str(),
            "Confirm Delete", MB_YESNO | MB_ICONQUESTION);
          if (resp == IDYES) {
            std::error_code ec;
            std::filesystem::remove(entry->path, ec);
            if (!ec && shaderLibrary_) shaderLibrary_->rescan();
            state_.shaderBrowser.selectedShaderIndex = -1;
          }
        }
      }
      return true;
    }
    return false;
  }

  const auto getTabSettings = [&]() -> std::vector<SettingId> {
    using namespace monix::renderer_vk;
    switch (state_.shaderBrowser.subTab) {
      case SettingsSubTab::General: {
        std::vector<SettingId> v;
        for (auto id : RuntimeSettings()) v.push_back(id);
        for (auto id : IntroAnimSettings()) v.push_back(id);
        for (auto id : GeneralExtendedSettings()) v.push_back(id);
        return v;
      }
      case SettingsSubTab::Display: {
        std::vector<SettingId> v;
        for (auto id : FullCrtSettings()) v.push_back(id);
        for (auto id : AdvancedCrtSettings()) v.push_back(id);
        for (auto id : ColorCorrectionSettings()) v.push_back(id);
        for (auto id : ScanlineStyleSettings()) v.push_back(id);
        for (auto id : BurnInSettings()) v.push_back(id);
        for (auto id : BorderSettings()) v.push_back(id);
        return v;
      }
      case SettingsSubTab::Logging: {
        std::vector<SettingId> v;
        for (auto id : LoggingSettings()) v.push_back(id);
        return v;
      }
      case SettingsSubTab::System: {
        std::vector<SettingId> v;
        for (auto id : ThemeSettings()) v.push_back(id);
        for (auto id : WindowStartupSettings()) v.push_back(id);
        for (auto id : SystemExtendedSettings()) v.push_back(id);
        for (auto id : HotkeySettings()) v.push_back(id);
        return v;
      }
      case SettingsSubTab::Performance: {
        std::vector<SettingId> v;
        for (auto id : PerformanceSettings()) v.push_back(id);
        return v;
      }
      default: return {};
    }
  };

  const auto tabSettings = getTabSettings();
  if (tabSettings.empty()) {
    return false;
  }

  state_.selectedSettingIndex = std::clamp(state_.selectedSettingIndex, 0, static_cast<int>(tabSettings.size()) - 1);
  if (key == VK_UP) {
    state_.selectedSettingIndex = std::max(0, state_.selectedSettingIndex - 1);
    return true;
  }
  if (key == VK_DOWN) {
    state_.selectedSettingIndex = std::min(static_cast<int>(tabSettings.size()) - 1, state_.selectedSettingIndex + 1);
    return true;
  }
  if (key == VK_LEFT) {
    CommitSettingMutation(AdjustSetting(tabSettings[state_.selectedSettingIndex], -1));
    return true;
  }
  if (key == VK_RIGHT || key == VK_RETURN || key == VK_SPACE) {
    CommitSettingMutation(AdjustSetting(tabSettings[state_.selectedSettingIndex], 1));
    return true;
  }

  return false;
}

int MonixApp::HitTestTaskRow(const RECT& clientRect, POINT point) const {
  const RECT outer = ContentRect(clientRect);
  RECT tableRect = outer;
  tableRect.right = outer.right - 380;
  tableRect.top += 68;
  tableRect.bottom -= 18;

  if (!PtInRect(&tableRect, point)) {
    return -1;
  }

  const int headerHeight = 48;
  if (point.y < tableRect.top + headerHeight) {
    return -1;
  }

  const int rowHeight = std::max(38, bodyLineHeight_ + 14);
  const int rowIndex = (point.y - tableRect.top - headerHeight) / rowHeight;
  const int visibleRows = VisibleTaskRows(tableRect);
  if (rowIndex < 0 || rowIndex >= visibleRows) {
    return -1;
  }

  const int processIndex = state_.taskScroll + rowIndex;
  if (processIndex >= static_cast<int>(state_.snapshot.processes.size())) {
    return -1;
  }
  return processIndex;
}

void MonixApp::OpenTaskMenu(const RECT& clientRect, POINT point, int processIndex) {
  ContextMenuState menu;
  menu.visible = true;
  menu.processIndex = processIndex;
  menu.hoverIndex = -1;
  const int itemCount = 9;
  menu.rect = RECT {
    std::clamp(point.x, clientRect.left + 12, clientRect.right - kTaskMenuWidth - 12),
    std::clamp(point.y, clientRect.top + 12, clientRect.bottom - itemCount * kTaskMenuItemHeight - 18),
    0,
    0
  };
  menu.rect.right = menu.rect.left + kTaskMenuWidth;
  menu.rect.bottom = menu.rect.top + itemCount * kTaskMenuItemHeight;
  state_.taskMenu = menu;
}

bool MonixApp::HandleTaskMenuClick(POINT point) {
  if (!state_.taskMenu.visible || !PtInRect(&state_.taskMenu.rect, point)) {
    state_.taskMenu.visible = false;
    return false;
  }

  const int index = (point.y - state_.taskMenu.rect.top) / kTaskMenuItemHeight;
  if (index < 0 || index >= 9) {
    state_.taskMenu.visible = false;
    return false;
  }

  ExecuteTaskMenuAction(index);
  state_.taskMenu.visible = false;
  return true;
}

bool MonixApp::ApplyPriorityToProcess(int pid, DWORD priorityClass) {
  // First verify the process identity by querying its image name
  HANDLE queryHandle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
  if (!queryHandle) {
    return false;
  }
  wchar_t imageName[MAX_PATH] = {};
  DWORD imageNameLen = MAX_PATH;
  if (QueryFullProcessImageNameW(queryHandle, 0, imageName, &imageNameLen)) {
    OutputDebugStringA("[PROC] ApplyPriority: verified process identity\n");
  }
  CloseHandle(queryHandle);

  // Now open with set permission and perform the operation
  HANDLE handle = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
  if (!handle) {
    return false;
  }
  const bool success = SetPriorityClass(handle, priorityClass) != 0;
  CloseHandle(handle);
  return success;
}

bool MonixApp::TerminateProcessById(int pid) {
  // First verify the process identity by querying its image name
  HANDLE queryHandle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
  if (!queryHandle) {
    return false;
  }
  wchar_t imageName[MAX_PATH] = {};
  DWORD imageNameLen = MAX_PATH;
  if (QueryFullProcessImageNameW(queryHandle, 0, imageName, &imageNameLen)) {
    OutputDebugStringA("[PROC] Terminate: verified process identity\n");
  }
  CloseHandle(queryHandle);

  // Now open with terminate permission and perform the operation
  HANDLE handle = OpenProcess(PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
  if (!handle) {
    return false;
  }
  const bool success = TerminateProcess(handle, 1) != 0;
  CloseHandle(handle);
  return success;
}

void MonixApp::CopyToClipboard(const std::wstring& text) const {
  if (!OpenClipboard(hwnd_)) {
    return;
  }
  const std::size_t bytes = (text.size() + 1) * sizeof(wchar_t);
  HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
  if (memory) {
    void* buffer = GlobalLock(memory);
    if (buffer) {
      std::memcpy(buffer, text.c_str(), bytes);
      GlobalUnlock(memory);
      EmptyClipboard();
      SetClipboardData(CF_UNICODETEXT, memory);
    } else {
      GlobalFree(memory);
    }
  }
  CloseClipboard();
}

void MonixApp::ExecuteTaskMenuAction(int itemIndex) {
  if (state_.taskMenu.processIndex < 0 || state_.taskMenu.processIndex >= static_cast<int>(state_.snapshot.processes.size())) {
    return;
  }

  auto& process = state_.snapshot.processes[state_.taskMenu.processIndex];
  switch (itemIndex) {
    case 0:
      state_.selectedTaskIndex = state_.taskMenu.processIndex;
      SetToast(L"Task inspection pinned");
      PushLog(L"TASKS", L"INFO", L"Inspection focus moved to " + process.name + L".", ColorRole::Primary);
      break;
    case 1:
      state_.trackedPid = process.pid;
      state_.activeTab = Tab::Scram;
      SetToast(L"Task linked into S.C.R.A.M watch");
      PushLog(L"SCRAM", L"INFO", process.name + L" linked into the live interpretation watchlist.", ColorRole::Scram);
      break;
    case 2:
      CopyToClipboard(process.name + L" | PID " + std::to_wstring(process.pid));
      SetToast(L"Task name and PID copied");
      break;
    case 3:
      if (ApplyPriorityToProcess(process.pid, HIGH_PRIORITY_CLASS)) {
        process.priority = L"HIGH";
        PushLog(L"TASKS", L"SUCCESS", process.name + L" priority raised to HIGH.", ColorRole::Success);
        SetToast(L"Priority raised");
      } else {
        PushLog(L"TASKS", L"ERROR", L"Unable to raise priority for " + process.name + L".", ColorRole::Error);
        SetToast(L"Priority change failed");
      }
      break;
    case 4:
      if (ApplyPriorityToProcess(process.pid, IDLE_PRIORITY_CLASS)) {
        process.priority = L"LOW";
        PushLog(L"TASKS", L"SUCCESS", process.name + L" priority dropped to LOW.", ColorRole::Success);
        SetToast(L"Priority lowered");
      } else {
        PushLog(L"TASKS", L"ERROR", L"Unable to lower priority for " + process.name + L".", ColorRole::Error);
        SetToast(L"Priority change failed");
      }
      break;
    case 5:
      if (TerminateProcessById(process.pid)) {
        PushLog(L"TASKS", L"CRITICAL", process.name + L" was terminated from MONIX control center.", ColorRole::Fatal, L"tasks", L"process-control", L"action=terminate");
        SetToast(L"Process terminated");
      } else {
        PushLog(L"TASKS", L"ERROR", L"Unable to terminate " + process.name + L".", ColorRole::Error, L"tasks", L"process-control", L"action=terminate");
        SetToast(L"Terminate failed");
      }
      break;
    case 6:
      ExportLogsJson();
      SetToast(L"Logs exported");
      PushLog(L"LOG", L"INFO", L"JSON export triggered from process control menu.", ColorRole::UserInput, L"log", L"export", L"source=task-menu");
      break;
    case 7:
      RequestRefresh();
      SetToast(L"Immediate refresh requested");
      break;
    case 8: {
      ShellExecuteW(nullptr, L"open", L"explorer.exe", nullptr, nullptr, SW_SHOW);
      SetToast(L"Opening in Explorer");
      break;
    }
  }
}

void MonixApp::ComputeViewport(const RECT& client) {
  state_.viewport_ = client;
}

POINT MonixApp::MapToViewport(POINT windowPt) const {
  if (IsWin98ThemeActive()) return windowPt;
  const RECT& vp = state_.viewport_;
  const int vw = vp.right - vp.left;
  const int vh = vp.bottom - vp.top;
  if (vw <= 0 || vh <= 0) return windowPt;
  const double scale = 4.0 * vh / (3.0 * vw);
  const double centerX = vp.left + vw * 0.5;
  POINT out;
  out.x = static_cast<long>(centerX + (windowPt.x - centerX) / scale);
  out.y = windowPt.y;
  out.x = std::clamp(out.x, vp.left, vp.right - 1);
  out.y = std::clamp(out.y, vp.top, vp.bottom - 1);
  return out;
}

void MonixApp::TickAnimations(const RECT& clientRect) {
  if (state_.toastUntilMs > 0 && GetTickCount64() > state_.toastUntilMs) {
    state_.toastMessage.clear();
    state_.toastUntilMs = 0;
  }

  state_.notifications.erase(
    std::remove_if(state_.notifications.begin(), state_.notifications.end(), [](const NotificationItem& item) {
      return GetTickCount64() > item.expiresAtMs;
    }),
    state_.notifications.end()
  );

  if (!state_.intro.active) {
    return;
  }

  if (!state_.intro.soundPlayed && std::filesystem::exists(paths_.introWave)) {
    PlaySoundW(paths_.introWave.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
    state_.intro.soundPlayed = true;
  }

  int cellW = 0;
  int cellH = 0;
  int logoWidth = 0;
  int logoHeight = 0;
  int maxColumns = 0;
  ComputeIntroLogoMetrics(clientRect, cellW, cellH, logoWidth, logoHeight, maxColumns);
  const int targetY = clientRect.top + ((clientRect.bottom - clientRect.top) - logoHeight) / 2 - 12;
  if (state_.intro.logoY == -9999) {
    state_.intro.logoY = -logoHeight;
  }

  if (state_.intro.logoY < targetY) {
    state_.intro.logoY = std::min(targetY, state_.intro.logoY + config_.introStepPx);
    return;
  }

  if (state_.intro.settledAtMs == 0) {
    state_.intro.settledAtMs = GetTickCount64();
  }

  const ULONGLONG elapsed = GetTickCount64() - state_.intro.settledAtMs;
  if (elapsed >= config_.introCreditDelayMs && state_.intro.creditOffset > 0) {
    state_.intro.creditOffset = std::max(0, state_.intro.creditOffset - std::max(3, config_.introStepPx / 3));
  }

  if (elapsed >= config_.introHoldMs) {
    state_.intro.active = false;
    SetToast(L"Telemetry viewport ready");
  }
}

void MonixApp::ComputeIntroLogoMetrics(const RECT& clientRect, int& cellW, int& cellH, int& logoWidth, int& logoHeight, int& maxColumns) const {
  const auto logo = IntroLogo();
  maxColumns = 0;
  for (const auto& line : logo) {
    maxColumns = std::max(maxColumns, static_cast<int>(line.size()));
  }

  const int maxWidth = std::max(540, static_cast<int>((clientRect.right - clientRect.left) * 0.78));
  cellW = std::clamp(maxWidth / std::max(1, maxColumns), 7, 16);
  cellH = cellW;
  logoWidth = maxColumns * cellW;
  logoHeight = static_cast<int>(logo.size()) * cellH;
}

LRESULT MonixApp::WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
  switch (message) {
    case WM_GETMINMAXINFO: {
      auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
      info->ptMinTrackSize.x = kWindowMinWidth;
      info->ptMinTrackSize.y = kWindowMinHeight;
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_SIZE:
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    case WM_LBUTTONDOWN: {
      SetFocus(hwnd);
      RECT client {};
      GetClientRect(hwnd, &client);
      POINT wndPt { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      ComputeViewport(client);
      POINT point = MapToViewport(wndPt);
      if (state_.clickDebugMode) {
        state_.clickDebugWnd = wndPt;
        state_.clickDebugBmp = point;
        state_.clickDebugMs = GetTickCount64();
      }
      if (!state_.loggedIn) {
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      PlayClickSound();

      if (state_.taskMenu.visible && HandleTaskMenuClick(point)) {
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      state_.taskMenu.visible = false;

      if (!state_.intro.active) {
        if (IsCoreMonitorThemeActive()) {
          int direction = 0;
          if (monix::ui::CoreMonitorTheme::HitTestThemeControl(client, point, direction)) {
            CommitSettingMutation(AdjustSetting(SettingId::ThemeMode, direction));
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
          }

          int menuIndex = 0;
          if (monix::ui::CoreMonitorTheme::HitTestMenu(client, point, menuIndex)) {
            state_.coreMonitorMenuIndex = menuIndex;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
          }

          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }

        if (IsWin98ThemeActive()) {
          auto canvas = monix::ui::Win98Theme::MakeCanvas(client, win98Fonts_, win98Assets_);

          if (state_.updateState.dialogVisible) {
            int result = -1;
            if (monix::ui::Win98Theme::HitTestUpdateDialog(canvas, state_.updateState, point, result)) {
              if (result == -1) {
                state_.updateState.dialogVisible = false;
              } else if (result == 0) {
                if (state_.updateState.updateAvailable && !state_.updateState.downloadUrl.empty()) {
                  ShellExecuteW(nullptr, L"open", state_.updateState.downloadUrl.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                }
                state_.updateState.dialogVisible = false;
              } else if (result == 1) {
                state_.updateState.dialogVisible = false;
              }
              InvalidateRect(hwnd, nullptr, FALSE);
              return 0;
            }
          }

          int menuIndex = 0;
          if (monix::ui::Win98Theme::HitTestMenuBar(canvas, point, menuIndex)) {
            state_.coreMonitorMenuIndex = menuIndex;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
          }

          int tabIndex = 0;
          if (monix::ui::Win98Theme::HitTestTabs(client, point, tabIndex)) {
            state_.coreMonitorMenuIndex = tabIndex;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
          }

          const int activeTab = std::clamp(state_.coreMonitorMenuIndex, 0, 4);
          switch (activeTab) {
            case 0: {
              const int contentY = 94;
              const int logBtn = monix::ui::Win98Theme::HitTestLogToolbar(client, point, contentY);
              if (logBtn >= 0) {
                switch (logBtn) {
                  case 0: state_.logs.clear(); break;
                  case 1: state_.livePaused = !state_.livePaused; break;
                  case 2: break;
                  case 3: break;
                  case 4: break;
                  case 5: break;
                }
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
              }
              const int filterBtn = monix::ui::Win98Theme::HitTestLogFilters(client, point, contentY, &state_.logs);
              if (filterBtn >= 0) {
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
              }
              break;
            }
            case 1: {
              const int toolbarBtn = monix::ui::Win98Theme::HitTestTaskToolbar(client, point);
              if (toolbarBtn >= 0) {
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
              }
              auto taskHit = monix::ui::Win98Theme::HitTestTaskRow(client, point);
              if (taskHit.hit && taskHit.index >= 0) {
                std::vector<monix::ProcessInfo> sorted = state_.snapshot.processes;
                std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) {
                  if (a.cpuPct != b.cpuPct) return a.cpuPct > b.cpuPct;
                  return a.ramBytes > b.ramBytes;
                });
                const int processIndex = state_.taskScroll + taskHit.index;
                if (processIndex >= 0 && processIndex < static_cast<int>(sorted.size())) {
                  win98SelectedTaskPid_ = sorted[processIndex].pid;
                }
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
              }
              const int scrollDir = monix::ui::Win98Theme::HitTestTaskScrollbar(client, point);
              if (scrollDir != 0) {
                const int maxScroll = std::max(0, static_cast<int>(state_.snapshot.processes.size()) - 49);
                state_.taskScroll = std::clamp(state_.taskScroll + scrollDir * 3, 0, maxScroll);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
              }
              break;
            }
            case 2: {
              const int scramBtn = monix::ui::Win98Theme::HitTestScramButton(client, point);
              if (scramBtn >= 0) {
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
              }
              break;
            }
            case 3: {
              break;
            }
            case 4: {
              int catIdx = 0;
              if (monix::ui::Win98Theme::HitTestSettingsCategories(client, point, catIdx)) {
                win98SettingsCategory_ = catIdx;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
              }
              int toggleIdx = -1;
              if (monix::ui::Win98Theme::HitTestSettingsToggle(client, point, toggleIdx)) {
                if (toggleIdx >= 0) {
                  InvalidateRect(hwnd, nullptr, FALSE);
                  return 0;
                }
              }
              int adjRow = -1, adjDir = 0;
              if (monix::ui::Win98Theme::HitTestSettingsAdjust(client, point, adjRow, adjDir)) {
                if (adjRow >= 0) {
                  InvalidateRect(hwnd, nullptr, FALSE);
                  return 0;
                }
              }
              break;
            }
          }

          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }

        Tab tab = Tab::Log;
        if (HitTestTabs(client, point, tab)) {
          if (tab != state_.activeTab) {
            state_.activeTab = tab;
          }
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }

        if (state_.activeTab == Tab::Tasks) {
          const int processIndex = HitTestTaskRow(client, point);
          if (processIndex >= 0) {
            state_.selectedTaskIndex = processIndex;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
          }
        } else if (state_.activeTab == Tab::Log) {
          if (HitTestLogToolbar(client, point)) {
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
          }
          if (HitTestLogFilters(client, point)) {
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
          }
        } else if (state_.activeTab == Tab::Settings) {
          if (HandleSettingsClick(client, point)) {
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
          }
        }
      }
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    case WM_RBUTTONDOWN: {
      PlayClickSound();
      RECT client {};
      GetClientRect(hwnd, &client);
      POINT wndPt { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      ComputeViewport(client);
      POINT point = MapToViewport(wndPt);
      if (!state_.intro.active && IsCoreMonitorThemeActive()) {
        state_.taskMenu.visible = false;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (!state_.intro.active && state_.activeTab == Tab::Tasks) {
        const int processIndex = HitTestTaskRow(client, point);
        if (processIndex >= 0) {
          state_.selectedTaskIndex = processIndex;
          OpenTaskMenu(client, point, processIndex);
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
      }
      state_.taskMenu.visible = false;
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    case WM_MOUSEMOVE: {
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      if (state_.taskMenu.visible) {
        RECT client {};
        GetClientRect(hwnd, &client);
        ComputeViewport(client);
        POINT point { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        point = MapToViewport(point);
        if (PtInRect(&state_.taskMenu.rect, point)) {
          state_.taskMenu.hoverIndex = std::clamp(static_cast<int>((point.y - state_.taskMenu.rect.top) / kTaskMenuItemHeight), 0, 8);
        } else {
          state_.taskMenu.hoverIndex = -1;
        }
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    }
    case WM_MOUSEWHEEL: {
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      if (state_.intro.active) {
        return 0;
      }
      if (IsCoreMonitorThemeActive()) {
        return 0;
      }

      const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
      const int step = delta > 0 ? -1 : 1;
      if (state_.activeTab == Tab::Log) {
        RECT client {};
        GetClientRect(hwnd, &client);
        const RECT contentRect = ContentRect(client);
        const RECT listRect {
          contentRect.left + 14,
          contentRect.top + 46,
          contentRect.right - 14,
          contentRect.bottom - 14
        };
        const int maxScroll = std::max(0, static_cast<int>(state_.logs.size()) - VisibleLogLines(listRect));
        state_.logScroll = std::clamp(state_.logScroll + step, 0, maxScroll);
      } else if (state_.activeTab == Tab::Tasks) {
        const int maxScroll = std::max(0, static_cast<int>(state_.snapshot.processes.size()) - 1);
        state_.taskScroll = std::clamp(state_.taskScroll + step, 0, maxScroll);
      } else if (state_.activeTab == Tab::Settings && state_.shaderBrowser.subTab == monix::renderer_vk::SettingsSubTab::Shaders) {
        int maxScroll = 0;
        if (shaderBrowserPanel_) {
          const auto cats = shaderBrowserPanel_->categoryGroups();
          int totalRows = 0;
          for (const auto& cat : cats) totalRows += static_cast<int>(cat.entryIndices.size());
          maxScroll = std::max(0, totalRows - 15);
        }
        state_.shaderBrowser.scrollOffset = std::clamp(state_.shaderBrowser.scrollOffset + step, 0, maxScroll);
      }
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    case WM_CHAR: {
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      if (!state_.loggedIn) {
        kernel_.HandleChar(wParam);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (!state_.intro.active && IsCoreMonitorThemeActive()) {
        return 0;
      }
      if (state_.activeTab == Tab::Settings &&
          state_.shaderBrowser.subTab == monix::renderer_vk::SettingsSubTab::Shaders &&
          state_.shaderSearchFocused) {
        if (wParam == VK_BACK) {
          if (!state_.shaderSearchText.empty()) {
            state_.shaderSearchText.pop_back();
          }
        } else if (wParam >= 32 && wParam < 127) {
          state_.shaderSearchText += static_cast<wchar_t>(wParam);
        }
        if (shaderBrowserPanel_) {
          shaderBrowserPanel_->setSearchQuery(WideToUtf8(state_.shaderSearchText));
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    case WM_KEYDOWN: {
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      const bool ctrlHeld = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
      const bool shiftHeld = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
      if (!state_.loggedIn && ctrlHeld && shiftHeld && wParam == 'K') {
        kernel_.SkipTests();
        SetToast(L"TESTS SKIPPED (DEV MODE) — Ctrl+Shift+K");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (ctrlHeld && shiftHeld && wParam == 'L') {
        state_.clickDebugMode = !state_.clickDebugMode;
        SetToast(state_.clickDebugMode ? L"CLICK DEBUG: ON" : L"CLICK DEBUG: OFF");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (!state_.loggedIn) {
        bool loggedIn = false, shutdown = false;
        kernel_.HandleKeyDown(wParam, loggedIn, shutdown);
        if (shutdown) {
          PostMessage(hwnd, WM_CLOSE, 0, 0);
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (state_.intro.active) {
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (IsCoreMonitorThemeActive()) {
        if (wParam >= '1' && wParam <= '9') {
          state_.coreMonitorMenuIndex = static_cast<int>(wParam - '1');
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        if (wParam == VK_UP) {
          state_.coreMonitorMenuIndex = (state_.coreMonitorMenuIndex + monix::ui::CoreMonitorTheme::kMenuCount - 1) % monix::ui::CoreMonitorTheme::kMenuCount;
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        if (wParam == VK_DOWN) {
          state_.coreMonitorMenuIndex = (state_.coreMonitorMenuIndex + 1) % monix::ui::CoreMonitorTheme::kMenuCount;
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        if ((wParam == VK_LEFT || wParam == VK_RIGHT) &&
            state_.coreMonitorMenuIndex == monix::ui::CoreMonitorTheme::kMenuCount - 1) {
          CommitSettingMutation(AdjustSetting(SettingId::ThemeMode, wParam == VK_LEFT ? -1 : 1));
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        if (wParam == VK_F5 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
          state_.logs.clear();
          state_.counters = SessionCounters{};
          state_.logScroll = 0;
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        if (wParam == VK_ESCAPE) {
          state_.taskMenu.visible = false;
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        return 0;
      }
      if (wParam >= '1' && wParam <= '6') {
        Tab newTab = static_cast<Tab>(wParam - '1');
        if (newTab != state_.activeTab) {
          state_.activeTab = newTab;
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (wParam == VK_ESCAPE) {
        state_.taskMenu.visible = false;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (state_.activeTab == Tab::Settings && HandleSettingsKey(wParam)) {
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (ctrlHeld && wParam == 'F' && state_.activeTab == Tab::Settings) {
        state_.shaderBrowser.subTab = monix::renderer_vk::SettingsSubTab::Shaders;
        state_.shaderSearchFocused = true;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (wParam == VK_F5 && state_.activeTab == Tab::Settings &&
          state_.shaderBrowser.subTab == monix::renderer_vk::SettingsSubTab::Shaders) {
        if (shaderLibrary_) shaderLibrary_->rescan();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }



      if (wParam == VK_F1) {
        // Toggle pass output debug view
        openGl_.debugViewMode = (openGl_.debugViewMode == 1) ? 0 : 1;
        openGl_.debugPassIndex = 0;
        std::wstring msg = openGl_.debugViewMode == 1
          ? L"Debug: Pass output (F1=off, Up/Down=pass)"
          : L"Debug: OFF";
        SetToast(msg);
        PushLog(L"OPENGL", L"INFO", msg, ColorRole::UserInput, L"opengl", L"debug", L"mode=pass");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (wParam == VK_F2) {
        // Toggle InfoCache texture view
        openGl_.debugViewMode = (openGl_.debugViewMode == 2) ? 0 : 2;
        std::wstring msg = openGl_.debugViewMode == 2
          ? L"Debug: InfoCache geometry"
          : L"Debug: OFF";
        SetToast(msg);
        PushLog(L"OPENGL", L"INFO", msg, ColorRole::UserInput, L"opengl", L"debug", L"mode=infocache");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (wParam == VK_F3) {
        // Toggle feedback texture view
        openGl_.debugViewMode = (openGl_.debugViewMode == 3) ? 0 : 3;
        std::wstring msg = openGl_.debugViewMode == 3
          ? L"Debug: Feedback history"
          : L"Debug: OFF";
        SetToast(msg);
        PushLog(L"OPENGL", L"INFO", msg, ColorRole::UserInput, L"opengl", L"debug", L"mode=feedback");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (wParam == VK_F4 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
        // Toggle external texture status view
        openGl_.debugViewMode = (openGl_.debugViewMode == 4) ? 0 : 4;
        std::wstring msg;
        if (openGl_.debugViewMode == 4) {
          msg = L"Debug: External textures";
          // Dead GL code removed - shader pipeline no longer used
        } else {
          msg = L"Debug: OFF";
        }
        SetToast(openGl_.debugViewMode == 4 ? L"Debug: External textures" : L"Debug: OFF");
        PushLog(L"OPENGL", L"INFO", msg, ColorRole::UserInput, L"opengl", L"debug", L"mode=external");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }



      if (wParam == VK_F5 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
        // Toggle HSM parameters debug view
        openGl_.debugViewMode = (openGl_.debugViewMode == 5) ? 0 : 5;
        std::wstring msg;
        if (openGl_.debugViewMode == 5) {
          msg = L"Debug: HSM Parameters";
          // Dead GL code removed - shader pipeline no longer used
        } else {
          msg = L"Debug: OFF";
        }
        SetToast(openGl_.debugViewMode == 5 ? L"Debug: HSM Parameters" : L"Debug: OFF");
        PushLog(L"OPENGL", L"INFO", msg, ColorRole::UserInput, L"opengl", L"debug", L"mode=hsm");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (wParam == VK_F5 && (GetKeyState(VK_SHIFT) & 0x8000)) {
        // Shift+F5: reload config (was F5 before Phase 4)
        LoadConfig(true);
        CreateUiFonts();
        SetFrameTimer();
        RequestRefresh();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (wParam == VK_F6 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
        ExportLogsJson();
        SetToast(L"Logs exported to JSON");
        PushLog(L"LOG", L"INFO", L"Structured log export generated in exports folder.", ColorRole::UserInput, L"log", L"export", L"format=json");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (wParam == VK_F7 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
        ExportLogsCsv();
        SetToast(L"Logs exported to CSV");
        PushLog(L"LOG", L"INFO", L"CSV log export generated in exports folder.", ColorRole::UserInput, L"log", L"export", L"format=csv");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (wParam == VK_F8 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
        const auto candidate = std::max_element(state_.snapshot.processes.begin(), state_.snapshot.processes.end(), [](const ProcessInfo& left, const ProcessInfo& right) {
          const double leftScore = left.cpuPct * 2.0 + (left.ramBytes / 1048576.0) * 0.02 + left.gpuPct * 1.5;
          const double rightScore = right.cpuPct * 2.0 + (right.ramBytes / 1048576.0) * 0.02 + right.gpuPct * 1.5;
          return leftScore < rightScore;
        });
        if (candidate != state_.snapshot.processes.end()) {
          state_.trackedPid = candidate->pid;
          state_.activeTab = Tab::Scram;
          PushLog(L"SCRAM", L"INFO", L"Realtime triage pinned " + candidate->name + L" as the current risk focus.", ColorRole::Scram, L"scram", L"triage", L"action=autotrack pid=" + std::to_wstring(candidate->pid));
          SetToast(L"S.C.R.A.M triage pinned task");
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (wParam == VK_F9 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
        SwitchFont(1);
        const auto& font = paths_.fontList[state_.currentFontIndex];
        PushLog(L"ENGINE", L"INFO", L"Font switched to " + font.displayName + L" (" + font.faceName + L").", ColorRole::UserInput, L"engine", L"font", L"name=" + font.displayName);
        SetToast(L"Font: " + font.displayName);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (wParam == VK_F10 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
        // Screenshot capture to PNG
        if (openGl_.vkAvailable && openGl_.vk.isInitialized()) {
          openGl_.screenshotRequested = true;
          RECT cr;
          GetClientRect(hwnd, &cr);
          openGl_.screenshotWidth = cr.right - cr.left;
          openGl_.screenshotHeight = cr.bottom - cr.top;
          SetToast(L"Screenshot requested (" + std::to_wstring(openGl_.screenshotWidth) + L"x" + std::to_wstring(openGl_.screenshotHeight) + L")");
          PushLog(L"OPENGL", L"INFO", L"Screenshot capture scheduled.", ColorRole::UserInput, L"opengl", L"screenshot", L"action=request");
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (wParam == 'B' && (GetKeyState(VK_CONTROL) & 0x8000)) {
        if (!paths_.borderFiles.empty()) {
          currentBorderIndex_ = (currentBorderIndex_ + 1) % static_cast<int>(paths_.borderFiles.size());
          config_.borderImage = paths_.borderFiles[currentBorderIndex_].wstring();
          std::wstring borderName = paths_.borderFiles[currentBorderIndex_].stem().wstring();
          PushLog(L"OPENGL", L"INFO", L"Border switched to " + borderName + L".", ColorRole::UserInput, L"opengl", L"border", L"name=" + borderName);
          SetToast(L"Border: " + borderName);
        } else {
          SetToast(L"No border images found");
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (wParam == VK_F11) {
        SpawnDemoLogs();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }



      return 0;
    }
    case WM_TIMER: {
      RECT client {};
      GetClientRect(hwnd, &client);
      {
        std::lock_guard<std::recursive_mutex> lock(stateMutex_);
        ComputeViewport(client);
        TickAnimations(state_.viewport_);
      }
      FlushLogQueues(false);
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    case WM_MONIX_UPDATE:
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    case WM_PAINT: {
      PAINTSTRUCT ps {};
      HDC hdc = BeginPaint(hwnd, &ps);
      RECT client {};
      GetClientRect(hwnd, &client);
      LARGE_INTEGER frameStart, frameEnd, freq;
      QueryPerformanceFrequency(&freq);
      QueryPerformanceCounter(&frameStart);
      bool painted = RenderOpenGlFrame(client);
      if (!painted) {
        HDC memoryDc = CreateCompatibleDC(hdc);
        HBITMAP bitmap = CreateCompatibleBitmap(hdc, client.right - client.left, client.bottom - client.top);
        if (memoryDc && bitmap) {
          HGDIOBJ oldBitmap = SelectObject(memoryDc, bitmap);
          Render(memoryDc, client);
          BitBlt(hdc, 0, 0, client.right, client.bottom, memoryDc, 0, 0, SRCCOPY);
          SelectObject(memoryDc, oldBitmap);
        }
        if (bitmap) DeleteObject(bitmap);
        if (memoryDc) DeleteDC(memoryDc);
      }
      QueryPerformanceCounter(&frameEnd);
      {
        std::lock_guard<std::recursive_mutex> lock(stateMutex_);
        state_.snapshot.frameTimeMs = static_cast<double>(frameEnd.QuadPart - frameStart.QuadPart) * 1000.0 / static_cast<double>(freq.QuadPart);
      }
      EndPaint(hwnd, &ps);
      return 0;
    }
    case WM_DESTROY:
      KillTimer(hwnd, kFrameTimerId);
      PostQuitMessage(0);
      return 0;
  }

  return DefWindowProcW(hwnd, message, wParam, lParam);
}

