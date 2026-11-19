#include "ui/render/GdiRenderer.hpp"

namespace monix::ui {

GdiRenderer::GdiRenderer(PaintFn paint) : paint_(std::move(paint)) {}

GdiRenderer::~GdiRenderer() {
  shutdown();
}

bool GdiRenderer::initialize(HWND hwnd) {
  if (!hwnd) {
    available_ = false;
    return false;
  }
  hwnd_ = hwnd;
  available_ = true;
  return true;
}

void GdiRenderer::shutdown() {
  releaseBuffers();
  hwnd_ = nullptr;
  available_ = false;
}

void GdiRenderer::resize(int width, int height) {
  if (width <= 0 || height <= 0) {
    releaseBuffers();
    return;
  }
  if (memoryDc_ && (bufWidth_ != width || bufHeight_ != height)) {
    releaseBuffers();
  }
}

bool GdiRenderer::ensureBuffers(HDC targetDc, int width, int height) {
  if (!targetDc || width <= 0 || height <= 0) {
    return false;
  }
  if (memoryDc_ && bitmap_ && bufWidth_ == width && bufHeight_ == height) {
    return true;
  }
  releaseBuffers();

  memoryDc_ = CreateCompatibleDC(targetDc);
  if (!memoryDc_) {
    return false;
  }
  bitmap_ = CreateCompatibleBitmap(targetDc, width, height);
  if (!bitmap_) {
    DeleteDC(memoryDc_);
    memoryDc_ = nullptr;
    return false;
  }
  oldBitmap_ = SelectObject(memoryDc_, bitmap_);
  bufWidth_ = width;
  bufHeight_ = height;
  return true;
}

void GdiRenderer::releaseBuffers() {
  if (memoryDc_ && oldBitmap_) {
    SelectObject(memoryDc_, oldBitmap_);
    oldBitmap_ = nullptr;
  }
  if (bitmap_) {
    DeleteObject(bitmap_);
    bitmap_ = nullptr;
  }
  if (memoryDc_) {
    DeleteDC(memoryDc_);
    memoryDc_ = nullptr;
  }
  bufWidth_ = 0;
  bufHeight_ = 0;
}

bool GdiRenderer::renderFrame(HDC targetDc, const RECT& clientRect) {
  if (!available_ || !paint_ || !targetDc) {
    return false;
  }
  const int width = clientRect.right - clientRect.left;
  const int height = clientRect.bottom - clientRect.top;
  if (width <= 0 || height <= 0) {
    return false;
  }
  if (!ensureBuffers(targetDc, width, height)) {
    return false;
  }

  RECT bufferRect { 0, 0, width, height };
  paint_(memoryDc_, bufferRect);
  BitBlt(targetDc, 0, 0, width, height, memoryDc_, 0, 0, SRCCOPY);
  return true;
}

}  // namespace monix::ui
