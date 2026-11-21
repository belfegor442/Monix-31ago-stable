#include <doctest/doctest.h>

#include "themes/Shared/ThemeManifest.hpp"

#include <filesystem>
#include <fstream>

namespace {
std::filesystem::path WriteTempTheme(const std::wstring& name, const std::string& content) {
  const auto dir = std::filesystem::temp_directory_path() / "monix_theme_manifest_test";
  std::filesystem::create_directories(dir);
  const auto file = dir / name;
  std::ofstream out(file, std::ios::binary);
  out << content;
  out.close();
  return file;
}
}  // namespace

TEST_CASE("ThemeManifest parses a Windows-style .theme file") {
  const auto file = WriteTempTheme(L"kernel98.theme",
      "; Monix theme manifest\r\n"
      "[Theme]\r\n"
      "DisplayName=Windows 98\r\n"
      "\r\n"
      "[Monix]\r\n"
      "ThemeMode=4\r\n"
      "AssetDir=themes\\Windows 98\\Assets\r\n"
      "UIFont=themes\\Windows 98\\MS Sans Serif Bold.ttf\r\n"
      "LogFont=fonts\\Ac437_SperryPC_8x16.ttf\r\n"
      "FontMarkers=SPERRY;PC;MONO\r\n");

  const monix::ui::ThemeManifest manifest = monix::ui::LoadThemeManifest(file);

  CHECK(manifest.valid);
  CHECK(manifest.displayName == L"Windows 98");
  CHECK(manifest.themeMode == 4);
  CHECK(manifest.assetDir == std::filesystem::path(L"themes") / L"Windows 98" / L"Assets");
  CHECK(manifest.uiFont == std::filesystem::path(L"themes") / L"Windows 98" / L"MS Sans Serif Bold.ttf");
  CHECK(manifest.logFont == std::filesystem::path(L"fonts") / L"Ac437_SperryPC_8x16.ttf");
  REQUIRE(manifest.fontMarkers.size() == 3);
  CHECK(manifest.fontMarkers[0] == L"SPERRY");
  CHECK(manifest.fontMarkers[2] == L"MONO");

  std::filesystem::remove_all(file.parent_path());
}

TEST_CASE("ThemeManifest returns invalid result for a missing file") {
  const monix::ui::ThemeManifest manifest =
      monix::ui::LoadThemeManifest(std::filesystem::temp_directory_path() / "monix_missing.theme");

  CHECK_FALSE(manifest.valid);
  CHECK(manifest.displayName.empty());
  CHECK(manifest.themeMode == -1);
  CHECK(manifest.fontMarkers.empty());
}
