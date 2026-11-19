#pragma once

#include "../../core/TextUtils.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace monix::ui {

// Theme manifest parsed from a Windows-style .theme INI file.
// Paths inside the manifest are relative to the application root directory.
struct ThemeManifest {
  bool valid = false;
  std::wstring displayName;
  int themeMode = -1;
  std::filesystem::path assetDir;
  std::filesystem::path uiFont;
  std::filesystem::path logFont;
  std::vector<std::wstring> fontMarkers;
};

inline ThemeManifest LoadThemeManifest(const std::filesystem::path& file) {
  ThemeManifest manifest;
  std::ifstream in(file, std::ios::binary);
  if (!in.is_open()) {
    return manifest;
  }

  std::string section;
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    const std::string trimmed = TrimAscii(line);
    if (trimmed.empty() || trimmed[0] == ';' || trimmed[0] == '#') {
      continue;
    }
    if (trimmed.front() == '[' && trimmed.back() == ']') {
      section = ToLowerAscii(TrimAscii(trimmed.substr(1, trimmed.size() - 2)));
      continue;
    }
    const auto eq = trimmed.find('=');
    if (eq == std::string::npos) {
      continue;
    }
    const std::string key = ToLowerAscii(TrimAscii(trimmed.substr(0, eq)));
    const std::string value = TrimAscii(trimmed.substr(eq + 1));
    if (section == "theme") {
      if (key == "displayname") {
        manifest.displayName = Utf8ToWide(value);
      }
    } else if (section == "monix") {
      if (key == "thememode") {
        int parsed = -1;
        if (TryParseInt(value, parsed)) {
          manifest.themeMode = parsed;
        }
      } else if (key == "assetdir") {
        manifest.assetDir = std::filesystem::path(Utf8ToWide(value));
      } else if (key == "uifont") {
        manifest.uiFont = std::filesystem::path(Utf8ToWide(value));
      } else if (key == "logfont") {
        manifest.logFont = std::filesystem::path(Utf8ToWide(value));
      } else if (key == "fontmarkers") {
        for (const std::wstring& part : Split(Utf8ToWide(value), L';')) {
          const std::wstring marker = Trim(part);
          if (!marker.empty()) {
            manifest.fontMarkers.push_back(marker);
          }
        }
      }
    }
  }
  manifest.valid = true;
  return manifest;
}

inline ThemeManifest LoadThemeManifest(const std::filesystem::path& rootDir,
                                       const std::filesystem::path& themeFolder,
                                       const std::wstring& fileName) {
  return LoadThemeManifest(rootDir / "themes" / themeFolder / fileName);
}

}  // namespace monix::ui
