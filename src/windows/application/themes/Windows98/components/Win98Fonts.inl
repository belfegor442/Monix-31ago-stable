#pragma once
  static void EnsureScaledFonts(Win98ThemeFonts& fonts, float scale, const std::filesystem::path& rootDir) {
    if (fonts.lastFontScale > 0.0f && std::abs(fonts.lastFontScale - scale) < 0.01f) return;
    fonts.Destroy();

    static std::wstring uiFace = L"MS Sans Serif";
    static std::wstring logFace = L"Perfect DOS VGA 437 Win";

    if (!fonts.fontsLoaded) {
      const ThemeManifest manifest = LoadThemeManifest(rootDir, L"Windows 98", L"kernel98.theme");
      const auto uiTtf = rootDir / (manifest.uiFont.empty()
        ? std::filesystem::path(L"themes") / L"Windows 98" / L"MS Sans Serif Bold.ttf"
        : manifest.uiFont);
      const auto logTtf = rootDir / (manifest.logFont.empty()
        ? std::filesystem::path(L"fonts") / L"Perfect DOS VGA 437 Win.ttf"
        : manifest.logFont);
      if (std::filesystem::exists(uiTtf)) {
        AddFontResourceExW(uiTtf.c_str(), FR_PRIVATE, nullptr);
        auto name = monix::ReadTtfFaceName(uiTtf);
        if (!name.empty()) uiFace = name;
      }
      if (std::filesystem::exists(logTtf)) {
        AddFontResourceExW(logTtf.c_str(), FR_PRIVATE, nullptr);
        auto name = monix::ReadTtfFaceName(logTtf);
        if (!name.empty()) logFace = name;
      }
      fonts.fontsLoaded = true;
    }

    const int msH = (std::max)(12, static_cast<int>(16 * scale));
    const int titleH = (std::max)(12, static_cast<int>(16 * scale));
    const int menuH = (std::max)(11, static_cast<int>(15 * scale));
    const int smallH = (std::max)(10, static_cast<int>(13 * scale));
    const int logH = (std::max)(10, static_cast<int>(13 * scale));
    fonts.msSansSerif = CreateFontW(-msH, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
      DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
      DEFAULT_PITCH | FF_SWISS, uiFace.c_str());
    fonts.titleBar = CreateFontW(-titleH, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
      DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
      DEFAULT_PITCH | FF_SWISS, uiFace.c_str());
    fonts.menuFont = CreateFontW(-menuH, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
      DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
      DEFAULT_PITCH | FF_SWISS, uiFace.c_str());
    fonts.smallFont = CreateFontW(-smallH, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
      DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
      DEFAULT_PITCH | FF_SWISS, uiFace.c_str());
    fonts.logFont = CreateFontW(-logH, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
      DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
      FIXED_PITCH | FF_MODERN, logFace.c_str());
    fonts.lineHeight = (std::max)(16, static_cast<int>(18 * scale));
    fonts.smallLineHeight = (std::max)(12, static_cast<int>(14 * scale));
    fonts.logLineHeight = (std::max)(12, static_cast<int>(14 * scale));
    fonts.lastFontScale = scale;
  }
