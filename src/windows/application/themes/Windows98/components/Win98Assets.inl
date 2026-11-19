#pragma once
  static void LoadAssets(Win98Assets& assets, const std::filesystem::path& rootDir) {
    const ThemeManifest manifest = LoadThemeManifest(rootDir, L"Windows 98", L"kernel98.theme");
    const auto assetDir = manifest.assetDir.empty()
      ? std::filesystem::path(L"themes") / L"Windows 98" / L"Assets"
      : manifest.assetDir;
    const auto base = rootDir / assetDir;
    auto load = [](Gdiplus::Bitmap*& target, const std::filesystem::path& file) {
      delete target;
      target = LoadWin98AssetBitmap(file);
    };
    load(assets.windowBase, base / L"Window_Base.png");
    load(assets.windowHeader, base / L"Window_Header.png");
    load(assets.windowHeaderInactive, base / L"Window_Header_Inactive.png");
    load(assets.windowHeaderResizable, base / L"Window_Header_Resizable.png");
    load(assets.windowHeaderResizableInactive, base / L"Window_Header_Resizable_Inactive.png");
    load(assets.buttonNormal, base / L"Windows_Button.png");
    load(assets.buttonFocus, base / L"Windows_Button_Focus.png");
    load(assets.buttonFocusOutlined, base / L"Windows_Button_Focus_Outlined.png");
    load(assets.buttonInactive, base / L"Windows_Button_Inactive.png");
    load(assets.buttonPressed, base / L"Windows_Button_Pressed.png");
    load(assets.buttonPressedOutlined, base / L"Windows_Button_Pressed_Outlined.png");
    load(assets.dividerLine, base / L"Windows_Divider_Line.png");
    load(assets.icons, base / L"Windows_Icons.png");
    const auto iconDir = base / L"Icons" / L"png";
    const std::array<std::filesystem::path, 5> tabIconFiles {
      iconDir / L"event_log.png",
      iconDir / L"computer_taskmgr-0.png",
      iconDir / L"bar_graph-0.png",
      iconDir / L"computer_gear.png",
      iconDir / L"settings_gear-0.png"
    };
    for (std::size_t i = 0; i < assets.tabIcons.size(); ++i) {
      load(assets.tabIcons[i], tabIconFiles[i]);
    }
    load(assets.innerFrame, base / L"Windows_Inner_Frame.png");
    load(assets.innerFrameInverted, base / L"Windows_Inner_Frame_Inverted.png");
    load(assets.progressFill, base / L"Windows_Progress_Fill.png");
    load(assets.ratio, base / L"Windows_Ratio.png");
    load(assets.ratioInactive, base / L"Windows_Ratio_Inactive.png");
    load(assets.ratioSelected, base / L"Windows_Ratio_Selected.png");
    load(assets.sidebarUnderside, base / L"Windows_SideBar_Underside.png");
    load(assets.sliderBackground, base / L"Windows_Slider_Background.png");
    load(assets.sliderHandle, base / L"Windows_Slider_Handle.png");
    load(assets.toggleActive, base / L"Windows_Toggle_Active.png");
    load(assets.toggleInactive, base / L"Windows_Toggle_Inactive.png");
    load(assets.toggleSelected, base / L"Windows_Toggle_Selected.png");

    if (assets.titleIcon) {
      DestroyIcon(assets.titleIcon);
      assets.titleIcon = nullptr;
    }
    assets.titleIcon = static_cast<HICON>(LoadImageW(
        nullptr, (rootDir / L"ico.ico").c_str(), IMAGE_ICON, 16, 16,
        LR_LOADFROMFILE | LR_DEFAULTSIZE));
  }

