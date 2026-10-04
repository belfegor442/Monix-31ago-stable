#pragma once

#include <filesystem>

#include <windows.h>
#include <gdiplus.h>

namespace monix::ui {

Gdiplus::Bitmap* LoadWin98AssetBitmap(const std::filesystem::path& file);

}
