#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace monix::ui {

enum class RendererBackend : unsigned {
  Gdi = 0,
  GlVulkan = 1,
};

class IRenderer {
 public:
  virtual ~IRenderer() = default;

  virtual RendererBackend backend() const = 0;
  virtual const wchar_t* name() const = 0;
  virtual bool initialize(HWND hwnd) = 0;
  virtual void shutdown() = 0;

  // Renders one frame into targetDc for the given client rect.
  // Returns true if this backend produced/presented the frame.
  virtual bool renderFrame(HDC targetDc, const RECT& clientRect) = 0;

  virtual void resize(int width, int height) = 0;
  virtual bool isAvailable() const = 0;
};

}  // namespace monix::ui
