#pragma once

#include "IRenderer.hpp"

#include <functional>

namespace monix::ui {

// GDI software backend: double-buffered BitBlt path that delegates the
// actual UI paint to a host callback (MonixApp::Render).
class GdiRenderer final : public IRenderer {
 public:
  using PaintFn = std::function<void(HDC, const RECT&)>;

  explicit GdiRenderer(PaintFn paint);
  ~GdiRenderer() override;

  GdiRenderer(const GdiRenderer&) = delete;
  GdiRenderer& operator=(const GdiRenderer&) = delete;
  GdiRenderer(GdiRenderer&&) = delete;
  GdiRenderer& operator=(GdiRenderer&&) = delete;

  RendererBackend backend() const override { return RendererBackend::Gdi; }
  const wchar_t* name() const override { return L"GDI"; }

  bool initialize(HWND hwnd) override;
  void shutdown() override;
  bool renderFrame(HDC targetDc, const RECT& clientRect) override;
  void resize(int width, int height) override;
  bool isAvailable() const override { return available_; }

 private:
  bool ensureBuffers(HDC targetDc, int width, int height);
  void releaseBuffers();

  PaintFn paint_;
  HWND hwnd_ = nullptr;
  HDC memoryDc_ = nullptr;
  HBITMAP bitmap_ = nullptr;
  HGDIOBJ oldBitmap_ = nullptr;
  int bufWidth_ = 0;
  int bufHeight_ = 0;
  bool available_ = false;
};

}  // namespace monix::ui
