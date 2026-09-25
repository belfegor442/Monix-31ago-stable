#include "MonixApp.hpp"
#include "settings/AdjustSetting.hpp"

#include <commdlg.h>
#include <shellapi.h>

#include <algorithm>

using namespace monix;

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

  if (state_.shaderUi.panel.subTab == SettingsSubTab::General) {
    RECT leftPanel = contentArea;
    leftPanel.right = contentArea.left + static_cast<int>((contentArea.right - contentArea.left) * 0.52);
    RECT rightPanel = contentArea;
    rightPanel.left = leftPanel.right + 14;
    RECT leftBottom = contentArea;
    leftBottom.top = leftPanel.top + 58 + static_cast<int>(RuntimeSettings().size() * (rowHeight + 6)) + 14;
    appendPanel(leftPanel, RuntimeSettings(), leftPanel.top + 58);
    appendPanel(leftBottom, IntroAnimSettings(), leftBottom.top + 8);
    appendPanel(rightPanel, GeneralExtendedSettings(), rightPanel.top + 58);
  } else if (state_.shaderUi.panel.subTab == SettingsSubTab::Display) {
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
  } else if (state_.shaderUi.panel.subTab == SettingsSubTab::Logging) {
    RECT leftPanel = contentArea;
    leftPanel.right = contentArea.left + static_cast<int>((contentArea.right - contentArea.left) * 0.52);
    appendPanel(leftPanel, LoggingSettings(), leftPanel.top + 58);
  } else if (state_.shaderUi.panel.subTab == SettingsSubTab::System) {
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
  } else if (state_.shaderUi.panel.subTab == SettingsSubTab::Performance) {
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
    state_.shaderUi.panel.subTab = SettingsSubTab::General;
    return true;
  }
  if (PtInRect(&displayTab, point)) {
    state_.shaderUi.panel.subTab = SettingsSubTab::Display;
    return true;
  }
  if (PtInRect(&loggingTab, point)) {
    state_.shaderUi.panel.subTab = SettingsSubTab::Logging;
    return true;
  }
  if (PtInRect(&shadersTab, point)) {
    state_.shaderUi.panel.subTab = SettingsSubTab::Shaders;
    return true;
  }
  if (PtInRect(&systemTab, point)) {
    state_.shaderUi.panel.subTab = SettingsSubTab::System;
    return true;
  }
  if (PtInRect(&perfTab, point)) {
    state_.shaderUi.panel.subTab = SettingsSubTab::Performance;
    return true;
  }

  if (state_.shaderUi.panel.subTab == SettingsSubTab::General) {
    const auto rows = BuildSettingActionRects(clientRect);
    for (std::size_t index = 0; index < rows.size(); ++index) {
      const auto& row = rows[index];
      if (!PtInRect(&row.row, point)) {
        continue;
      }
      state_.shaderUi.selectedIndex = static_cast<int>(index);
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

  if (state_.shaderUi.panel.subTab == SettingsSubTab::Display || state_.shaderUi.panel.subTab == SettingsSubTab::Logging || state_.shaderUi.panel.subTab == SettingsSubTab::Performance) {
    const auto rows = BuildSettingActionRects(clientRect);
    for (std::size_t index = 0; index < rows.size(); ++index) {
      const auto& row = rows[index];
      if (!PtInRect(&row.row, point)) {
        continue;
      }
      state_.shaderUi.selectedIndex = static_cast<int>(index);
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

  if (state_.shaderUi.panel.subTab == SettingsSubTab::System) {
    const auto rows = BuildSettingActionRects(clientRect);
    for (std::size_t index = 0; index < rows.size(); ++index) {
      const auto& row = rows[index];
      if (!PtInRect(&row.row, point)) {
        continue;
      }
      state_.shaderUi.selectedIndex = static_cast<int>(index);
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

  if (state_.shaderUi.panel.subTab == SettingsSubTab::Shaders) {
    const RECT contentArea { outer.left, outer.top + subTabH + 8, outer.right, outer.bottom };

    const int filterBtnW = 80;
    const int filterBtnH = 26;
    const int filterGap = 8;
    int fx = contentArea.left + 14;

    auto hitFilterTab = [&](ShaderLanguageFilter tabFilter) -> bool {
      RECT btn { fx, contentArea.top + 4, fx + filterBtnW, contentArea.top + 4 + filterBtnH };
      fx += filterBtnW + filterGap;
      if (PtInRect(&btn, point)) {
        state_.shaderUi.panel.filter = tabFilter;
        state_.shaderUi.panel.selectedShaderIndex = -1;
        state_.shaderUi.panel.scrollOffset = 0;
        return true;
      }
      return false;
    };

    if (hitFilterTab(ShaderLanguageFilter::GLSL)) return true;
    if (hitFilterTab(ShaderLanguageFilter::Slang)) return true;
    if (hitFilterTab(ShaderLanguageFilter::Preset)) return true;

    RECT favBtn { fx, contentArea.top + 4, fx + filterBtnW + 20, contentArea.top + 4 + filterBtnH };
    if (PtInRect(&favBtn, point)) {
      state_.shaderUi.showFavoritesOnly = !state_.shaderUi.showFavoritesOnly;
      state_.shaderUi.panel.scrollOffset = 0;
      return true;
    }
    fx += filterBtnW + 20 + filterGap;

    const int listW = static_cast<int>((contentArea.right - contentArea.left) * 0.50);
    RECT filterBar = contentArea;
    filterBar.bottom = filterBar.top + 34;

    RECT searchBox { fx, contentArea.top + 4, contentArea.left + listW - 14, contentArea.top + 4 + filterBtnH };
    if (PtInRect(&searchBox, point)) {
      state_.shaderUi.searchFocused = true;
      return true;
    } else {
      state_.shaderUi.searchFocused = false;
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
            std::transform(ext.begin(), ext.end(), ext.begin(),
              [](unsigned char c) { return static_cast<char>(::tolower(c)); });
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
            if (shaderLibrary_) {
              shaderLibrary_->rescan();
              if (shaderBrowserPanel_) {
                shaderBrowserPanel_->setSearchQuery("");
                state_.shaderUi.searchText.clear();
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
                if (shaderLibrary_) shaderLibrary_->rescan();
                state_.shaderUi.panel.selectedShaderIndex = -1;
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

        for ([[maybe_unused]] const size_t libIdx : cat.entryIndices) {
          if (globalRow >= state_.shaderUi.panel.scrollOffset) {
            if (y + rowH > listPanel.bottom - 50) break;
            RECT rowRect { listPanel.left + innerPad + 12, y, listPanel.right - innerPad, y + rowH };
            if (PtInRect(&rowRect, point)) {
              state_.shaderUi.panel.selectedShaderIndex = globalRow;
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
  if (state_.shaderUi.panel.subTab == SettingsSubTab::Shaders) {
    if (state_.shaderUi.searchFocused) {
      if (key == VK_ESCAPE) {
        state_.shaderUi.searchFocused = false;
        state_.shaderUi.searchText.clear();
        if (shaderBrowserPanel_) shaderBrowserPanel_->setSearchQuery("");
        return true;
      }
      return true;
    }

    if (key == VK_UP) {
      state_.shaderUi.panel.selectedShaderIndex = std::max(0, state_.shaderUi.panel.selectedShaderIndex - 1);
      return true;
    }
    if (key == VK_DOWN) {
      int maxIdx = shaderBrowserPanel_ ? shaderBrowserPanel_->filteredShaderCount() - 1 : 0;
      state_.shaderUi.panel.selectedShaderIndex = std::min(maxIdx, state_.shaderUi.panel.selectedShaderIndex + 1);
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
            if (shaderLibrary_) shaderLibrary_->rescan();
            state_.shaderUi.panel.selectedShaderIndex = -1;
          }
        }
      }
      return true;
    }
    return false;
  }

  const auto getTabSettings = [&]() -> std::vector<SettingId> {
    using namespace monix::renderer_vk;
    switch (state_.shaderUi.panel.subTab) {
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

  state_.shaderUi.selectedIndex = std::clamp(state_.shaderUi.selectedIndex, 0, static_cast<int>(tabSettings.size()) - 1);
  if (key == VK_UP) {
    state_.shaderUi.selectedIndex = std::max(0, state_.shaderUi.selectedIndex - 1);
    return true;
  }
  if (key == VK_DOWN) {
    state_.shaderUi.selectedIndex = std::min(static_cast<int>(tabSettings.size()) - 1, state_.shaderUi.selectedIndex + 1);
    return true;
  }
  if (key == VK_LEFT) {
    CommitSettingMutation(AdjustSetting(tabSettings[state_.shaderUi.selectedIndex], -1));
    return true;
  }
  if (key == VK_RIGHT || key == VK_RETURN || key == VK_SPACE) {
    CommitSettingMutation(AdjustSetting(tabSettings[state_.shaderUi.selectedIndex], 1));
    return true;
  }

  return false;
}
