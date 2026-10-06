#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

#include "Win98AssetLoader.hpp"

#include <cstring>
#include <string>

namespace monix::ui {

Gdiplus::Bitmap* LoadWin98AssetBitmap(const std::filesystem::path& file) {
  if (file.empty() || !std::filesystem::exists(file)) return nullptr;

  int w = 0;
  int h = 0;
  int comp = 0;
  const std::string pathUtf8 = file.string();
  unsigned char* px = stbi_load(pathUtf8.c_str(), &w, &h, &comp, 4);
  if (!px || w <= 0 || h <= 0) {
    if (px) stbi_image_free(px);
    return nullptr;
  }

  const int count = w * h;
  for (int i = 0; i < count; ++i) {
    unsigned char* p = px + i * 4;
    if (p[0] == 212 && p[1] == 208 && p[2] == 200) {
      p[0] = 192;
      p[1] = 192;
      p[2] = 192;
    }
    const unsigned int a = p[3];
    p[0] = static_cast<unsigned char>((static_cast<unsigned int>(p[0]) * a) / 255u);
    p[1] = static_cast<unsigned char>((static_cast<unsigned int>(p[1]) * a) / 255u);
    p[2] = static_cast<unsigned char>((static_cast<unsigned int>(p[2]) * a) / 255u);
    // stb_image decodes to RGBA; PixelFormat32bppPARGB stores BGRA in memory.
    const unsigned char tmp = p[0];
    p[0] = p[2];
    p[2] = tmp;
  }

  auto* bmp = new Gdiplus::Bitmap(w, h, PixelFormat32bppPARGB);
  if (!bmp || bmp->GetLastStatus() != Gdiplus::Ok) {
    delete bmp;
    stbi_image_free(px);
    return nullptr;
  }

  Gdiplus::BitmapData data{};
  const Gdiplus::Rect rect(0, 0, w, h);
  if (bmp->LockBits(&rect, Gdiplus::ImageLockModeWrite, PixelFormat32bppPARGB, &data) == Gdiplus::Ok &&
      data.Stride > 0 && data.Scan0) {
    auto* dst = static_cast<unsigned char*>(data.Scan0);
    const size_t rowBytes = static_cast<size_t>(w) * 4u;
    for (int y = 0; y < h; ++y) {
      std::memcpy(dst + static_cast<size_t>(y) * static_cast<size_t>(data.Stride),
                  px + static_cast<size_t>(y) * rowBytes,
                  rowBytes);
    }
    bmp->UnlockBits(&data);
  }

  stbi_image_free(px);
  return bmp;
}

}
