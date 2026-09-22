#include "MonixApp_full.hpp"
#include "MonixAppHelpers_full.hpp"
#include "monixapp_globals.hpp"

int MonixApp::Run(HINSTANCE instance, int showCommand) {
  AddVectoredExceptionHandler(0, CrashVehHandler);
  instance_ = instance;
  if (!CreateMainWindow(instance, showCommand)) {
    return 1;
  }

  {
    std::lock_guard<std::recursive_mutex> lock(stateMutex_);
    if (openGl_.available) {
      PushLog(L"OPENGL", L"INFO", L"Window context ready: " + openGl_.version + L" on " + openGl_.renderer + L".", ColorRole::UserInput, L"opengl", L"bootstrap", L"ready=true");
      PushLog(L"OPENGL", L"INFO", openGl_.status, ColorRole::Primary, L"opengl", L"postprocess", L"ready=true");
    } else {
      PushLog(L"OPENGL", L"WARNING", L"Window OpenGL context is not available yet. Falling back to raw GDI.", ColorRole::Warning, L"opengl", L"bootstrap", L"ready=false");
    }
  }

  StartTelemetry();
  SetFrameTimer();

  MSG message {};
  while (GetMessageW(&message, nullptr, 0, 0) > 0) {
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }

  return static_cast<int>(message.wParam);
}

static monix::renderer_vk::GlPresetConfig parseGlslpPreset(
    const std::filesystem::path& glslpPath,
    const std::filesystem::path& rootDir) {
  monix::renderer_vk::GlPresetConfig config;
  std::ifstream file(glslpPath);
  if (!file.is_open()) return config;

  auto basePath = glslpPath.parent_path();
  int shaderCount = 0;
  std::string line;
  while (std::getline(file, line)) {
    if (line.empty() || line[0] == '#') continue;
    auto eq = line.find('=');
    if (eq == std::string::npos) continue;
    auto key = line.substr(0, eq);
    auto val = line.substr(eq + 1);
    auto trim = [](std::string& s) {
      while (!s.empty() && s.front() == ' ') s.erase(s.begin());
      while (!s.empty() && s.back() == ' ') s.pop_back();
      if (!s.empty() && s.front() == '"' && s.back() == '"') {
        s = s.substr(1, s.size() - 2);
      }
    };
    trim(key);
    trim(val);

    try {
      if (key == "shaders") {
        shaderCount = std::max(0, std::stoi(val));
        config.passes.resize(static_cast<size_t>(shaderCount));
      } else if (key == "textures") {
        std::istringstream ss(val);
        std::string tok;
        while (std::getline(ss, tok, ';')) {
          trim(tok);
          if (!tok.empty()) {
            config.textures[tok] = {};
          }
        }
      } else if (key.find("shader") == 0 && key.size() > 6) {
        int idx = std::stoi(key.substr(6));
        if (idx >= 0 && idx < (int)config.passes.size()) {
          auto shaderPath = basePath / val;
          if (!std::filesystem::exists(shaderPath)) {
            shaderPath = rootDir / "Shaders" / val;
          }
          if (!std::filesystem::exists(shaderPath)) {
            auto parent2 = basePath.parent_path();
            shaderPath = parent2 / val;
          }
          config.passes[idx].shaderPath = shaderPath;
        }
      } else if (key.find("filter_linear") == 0 && key.size() > 13) {
        int idx = std::stoi(key.substr(13));
        if (idx >= 0 && idx < (int)config.passes.size()) {
          config.passes[idx].linearFilter = (val == "true");
        }
      } else if (key.find("float_framebuffer") == 0 && key.size() > 17) {
        int idx = std::stoi(key.substr(17));
        if (idx >= 0 && idx < (int)config.passes.size()) {
          config.passes[idx].floatFramebuffer = (val == "true");
        }
      }
    } catch (const std::exception&) {
      continue;
    }
  }

  for (auto& [name, tex] : config.textures) {
    auto texPath = basePath / tex.path;
    if (!std::filesystem::exists(texPath)) {
      texPath = rootDir / "Shaders" / tex.path;
    }
    tex.path = texPath;
  }

  return config;
}

// Standalone SEH wrapper — MSVC forbids __try/__except in functions with C++
// destructors, so we isolate the Vulkan init call here to catch access violations
// from broken/incompatible Vulkan drivers without killing the process.
static bool TryInitVulkanSafe(VulkanRenderer& vk, HWND hwnd, uint32_t w, uint32_t h) {
  BOOL crashed = FALSE;
  __try {
    if (!vk.initialize(hwnd, w, h)) {
      return false;
    }
  } __except(EXCEPTION_EXECUTE_HANDLER) {
    crashed = TRUE;
  }
  if (crashed) {
    vk.shutdown();
    return false;
  }
  return true;
}

bool MonixApp::InitializeOpenGlBootstrap() {
  if (openGl_.available || openGl_.vkAvailable) {
    return true;
  }
  if (openGl_.vkFailed) {
    return false;
  }
  if (!hwnd_) {
    openGl_.status = L"Window handle is not ready";
    return false;
  }

  if (gdiplusToken_ == 0) {
    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    Gdiplus::GdiplusStartup(&gdiplusToken_, &gdiplusStartupInput, nullptr);
  }

  // Initialize Vulkan renderer — wrap in standalone SEH function to catch
  // access violations from broken Vulkan drivers (MSVC disallows __try in
  // functions with C++ destructors).
  RECT rc;
  if (!GetClientRect(hwnd_, &rc)) {
    openGl_.status = L"Unable to query window client rect";
    return false;
  }
  uint32_t width = static_cast<uint32_t>(std::max(1L, rc.right - rc.left));
  uint32_t height = static_cast<uint32_t>(std::max(1L, rc.bottom - rc.top));

  if (!TryInitVulkanSafe(openGl_.vk, hwnd_, width, height)) {
    openGl_.status = L"Vulkan initialization failed — running in GDI-only mode";
    openGl_.vkFailed = true;
    return false;
  }

  openGl_.vkAvailable = true;
  openGl_.available = true;
  openGl_.hwnd = hwnd_;

  // We still need a window DC for GDI UI rendering (Render() draws to a GDI bitmap)
  if (!openGl_.dc) {
    openGl_.dc = GetDC(hwnd_);
  }

  // Store device info strings
  std::string vendor = openGl_.vk.getVendor();
  std::string rendererName = openGl_.vk.getRenderer();
  std::string versionStr = openGl_.vk.getVersion();
  openGl_.vendor = Utf8ToWide(vendor);
  openGl_.renderer = Utf8ToWide(rendererName);
  openGl_.version = Utf8ToWide(versionStr);
  openGl_.status = L"Vulkan renderer active";

  PushLog(L"VULKAN", L"INFO",
    L"Vulkan renderer: " + openGl_.renderer +
    L" (" + openGl_.vendor + L") " + openGl_.version,
    ColorRole::Primary, L"vulkan", L"init", L"action=init");

  // Initialize shader preset renderer and load the first preset
  if (!paths_.crtShaderFile.empty() && std::filesystem::exists(paths_.crtShaderFile)) {
    FILE* slog = nullptr;
    auto slogPath = paths_.logsDir / "preset_load.log";
    fopen_s(&slog, slogPath.string().c_str(), "w");
    auto slogf = [&](const char* msg) { if (slog) { fprintf(slog, "%s\n", msg); fflush(slog); } };

    slogf("Starting ShaderRenderer init...");
    char pbuf[512];
    snprintf(pbuf, sizeof(pbuf), "rootDir = %s", paths_.rootDir.string().c_str());
    slogf(pbuf);
    snprintf(pbuf, sizeof(pbuf), "slangcPath = %s", (paths_.rootDir / "tools" / "slangc.exe").string().c_str());
    slogf(pbuf);
    snprintf(pbuf, sizeof(pbuf), "crtShaderFile = %s", paths_.crtShaderFile.string().c_str());
    slogf(pbuf);

    bool isGlslp = (paths_.crtShaderFile.extension() == ".glslp");
    if (isGlslp) {
      slogf("Detected .glslp preset — using OpenGL backend");
      if (!openGl_.glBackend.initialize(hwnd_)) {
        slogf("ERROR: GL backend init failed");
        if (slog) fclose(slog);
        return false;
      }
      auto glConfig = parseGlslpPreset(paths_.crtShaderFile, paths_.rootDir);
      slogf("Parsed .glslp: loading into GL backend...");
      if (openGl_.glBackend.loadPreset(glConfig)) {
        openGl_.glPresetActive = true;
        openGl_.presetLoaded = true;
        slogf("SUCCESS: GL backend loaded .glslp preset");
        openGl_.status = L"OpenGL GLSL preset active";
        PushLog(L"SHADER", L"INFO", L"Loaded .glslp preset via OpenGL",
          ColorRole::Primary, L"shader", L"load", L"action=load_gl");
      } else {
        slogf("ERROR: GL backend loadPreset failed");
        openGl_.glPresetActive = false;
      }
      if (slog) fclose(slog);
      return true;
    }

    monix::renderer_vk::RendererConfig cfg;
    cfg.rootDirectory = paths_.rootDir;
    cfg.slangcPath = paths_.rootDir / "tools" / "slangc.exe";
    cfg.compileShadersToSpirv = true;
    cfg.enableDebugDumps = true;

    openGl_.shaderRenderer = std::make_unique<monix::renderer_vk::ShaderRenderer>(std::move(cfg));
    openGl_.shaderRenderer->setRenderer(&openGl_.vk);
    if (shaderCompiler_) {
      shaderCompiler_->setRenderer(openGl_.shaderRenderer.get());
    }
    if (shaderRuntime_ && openGl_.shaderRenderer->shaderCache()) {
      shaderRuntime_->setCache(openGl_.shaderRenderer->shaderCache());
    }
    slogf("ShaderRenderer created, calling loadPreset...");

    if (openGl_.vk.isInitialized()) {
      openGl_.shaderRenderer->resize(
        openGl_.vk.swapchainWidth(), openGl_.vk.swapchainHeight());
      slogf("Output extent set for ShaderRenderer");
    }

    auto loadStatus = openGl_.shaderRenderer->loadPreset(paths_.crtShaderFile);
    if (loadStatus) {
      const auto* compiled = openGl_.shaderRenderer->compiledPreset();
      if (compiled) {
        openGl_.presetLoaded = true;
        snprintf(pbuf, sizeof(pbuf), "SUCCESS: %d passes, %d images, %d parameters",
          (int)compiled->passes.size(), (int)compiled->graph.images.size(),
          (int)compiled->graph.samplers.size());
        slogf(pbuf);
        for (size_t i = 0; i < compiled->passes.size(); i++) {
          snprintf(pbuf, sizeof(pbuf), "  pass[%d]: %s (vertex=%zu bytes, fragment=%zu bytes, spirv_v=%zu, spirv_f=%zu)",
            (int)i, compiled->passes[i].preset.shaderPath.filename().string().c_str(),
            compiled->passes[i].vertex.source.size(),
            compiled->passes[i].fragment.source.size(),
            compiled->passes[i].vertex.spirv.size(),
            compiled->passes[i].fragment.spirv.size());
          slogf(pbuf);
        }

        wchar_t wbuf[256];
        swprintf(wbuf, 256, L"Loaded preset: %d passes, %d images",
          (int)compiled->passes.size(), (int)compiled->graph.images.size());
        openGl_.status = wbuf;
        PushLog(L"SHADER", L"INFO", wbuf,
          ColorRole::Primary, L"shader", L"load", L"action=load");
      } else {
        slogf("loadStatus OK but compiledPreset() returned null");
      }
    } else {
      auto& err = loadStatus.message;
      slogf("loadPreset FAILED:");
      slogf(err.c_str());
      std::wstring werr = Utf8ToWide(err);
      PushLog(L"SHADER", L"ERROR",
        L"Preset load failed: " + werr,
        ColorRole::Error, L"shader", L"load", L"action=load_fail");
    }
    if (slog) fclose(slog);
  }

  return true;
}

void MonixApp::DestroyOpenGlUiSurface() {
  if (openGl_.oldUiBitmap && openGl_.uiDc) {
    SelectObject(openGl_.uiDc, openGl_.oldUiBitmap);
    openGl_.oldUiBitmap = nullptr;
  }
  if (openGl_.uiBitmap) {
    DeleteObject(openGl_.uiBitmap);
    openGl_.uiBitmap = nullptr;
  }
  if (openGl_.uiDc) {
    DeleteDC(openGl_.uiDc);
    openGl_.uiDc = nullptr;
  }
  openGl_.uiPixels = nullptr;
  openGl_.uiWidth = 0;
  openGl_.uiHeight = 0;
}

bool MonixApp::EnsureOpenGlUiSurface(int width, int height) {
  if (width <= 0 || height <= 0 || !openGl_.dc) {
    return false;
  }
  if (openGl_.uiBitmap && openGl_.uiWidth == width && openGl_.uiHeight == height) {
    return true;
  }

  DestroyOpenGlUiSurface();

  openGl_.uiDc = CreateCompatibleDC(openGl_.dc);
  if (!openGl_.uiDc) {
    openGl_.status = L"Unable to allocate UI backbuffer DC";
    return false;
  }

  BITMAPINFO info {};
  info.bmiHeader.biSize = sizeof(info.bmiHeader);
  info.bmiHeader.biWidth = width;
  info.bmiHeader.biHeight = height;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;

  openGl_.uiBitmap = CreateDIBSection(openGl_.dc, &info, DIB_RGB_COLORS, &openGl_.uiPixels, nullptr, 0);
  if (!openGl_.uiBitmap || !openGl_.uiPixels) {
    openGl_.status = L"Unable to allocate UI bitmap surface";
    DestroyOpenGlUiSurface();
    return false;
  }

  openGl_.oldUiBitmap = SelectObject(openGl_.uiDc, openGl_.uiBitmap);
  openGl_.uiWidth = width;
  openGl_.uiHeight = height;
  return true;
}

bool MonixApp::RenderOpenGlFrame(const RECT& clientRect) {
  ComputeViewport(clientRect);
  const int width = std::max(1L, clientRect.right - clientRect.left);
  const int height = std::max(1L, clientRect.bottom - clientRect.top);

  if (!InitializeOpenGlBootstrap()) {
    return false;
  }

  if (!openGl_.vkAvailable) {
    openGl_.status = L"Vulkan renderer not available";
    return false;
  }

  // Render GDI UI to full-window bitmap; MapToViewport handles CRT x-compression for mouse
  if (!EnsureOpenGlUiSurface(width, height)) {
    return false;
  }
  RECT fullClient { 0, 0, width, height };
  Render(openGl_.uiDc, fullClient);
  GdiFlush();

  if (openGl_.glPresetActive && openGl_.glBackend.isValid() && openGl_.vk.isInitialized()) {
    // GL preset path: convert GDI BGRA -> GL RGBA, render via GL, convert back, upload to Vulkan
    auto* bgraPixels = static_cast<const uint8_t*>(openGl_.uiPixels);
    uint32_t w = static_cast<uint32_t>(openGl_.uiWidth);
    uint32_t h = static_cast<uint32_t>(openGl_.uiHeight);

    const uint64_t pixelCount64 = static_cast<uint64_t>(w) * static_cast<uint64_t>(h);
    const uint64_t totalBytes = pixelCount64 * 4;
    if (totalBytes > 256ull * 1024ull * 1024ull) {
      return false;
    }
    std::vector<uint8_t> rgbaPixels(static_cast<size_t>(totalBytes));
    for (uint64_t i = 0; i < pixelCount64; i++) {
      rgbaPixels[i * 4 + 0] = bgraPixels[i * 4 + 2]; // R <- B
      rgbaPixels[i * 4 + 1] = bgraPixels[i * 4 + 1]; // G
      rgbaPixels[i * 4 + 2] = bgraPixels[i * 4 + 0]; // B <- R
      rgbaPixels[i * 4 + 3] = bgraPixels[i * 4 + 3]; // A
    }

    auto readback = openGl_.glBackend.execute(rgbaPixels.data(), w, h);
    if (!readback.pixels.empty() && readback.pixels.size() >= 4) {
      const size_t safeSize = readback.pixels.size() - (readback.pixels.size() % 4);
      std::vector<uint8_t> bgraResult(safeSize);
      for (size_t i = 0; i + 3 < safeSize; i += 4) {
        bgraResult[i + 0] = readback.pixels[i + 2]; // B <- R
        bgraResult[i + 1] = readback.pixels[i + 1]; // G
        bgraResult[i + 2] = readback.pixels[i + 0]; // R <- B
        bgraResult[i + 3] = readback.pixels[i + 3]; // A
      }

      bool frameOk = openGl_.vk.beginFrame(readback.width, readback.height);
      if (frameOk) {
        openGl_.vk.uploadTextureToImage(bgraResult.data(), readback.width, readback.height, true);
        openGl_.vk.endFrame();
        openGl_.vk.present();
      }
    }
  } else if (openGl_.presetLoaded && openGl_.shaderRenderer && openGl_.vk.isInitialized()) {
    // Vulkan preset path
    monix::renderer_vk::FrameImage srcFrame{};
    srcFrame.pixels = openGl_.uiPixels;
    srcFrame.extent = {static_cast<uint32_t>(openGl_.uiWidth), static_cast<uint32_t>(openGl_.uiHeight)};
    const uint64_t frameBytes = static_cast<uint64_t>(openGl_.uiWidth) * static_cast<uint64_t>(openGl_.uiHeight) * 4;
    if (frameBytes > 256ull * 1024ull * 1024ull || frameBytes > 0x7FFFFFFFULL) {
      return false;
    }
    srcFrame.bytes = static_cast<int>(frameBytes);
    monix::renderer_vk::FrameContext fc{};
    auto status = openGl_.shaderRenderer->render(fc, srcFrame.pixels ? &srcFrame : nullptr);
    char buf[256];
    snprintf(buf, sizeof(buf), "[MONIX] SHADER: ShaderRenderer::render %s\n", status.ok ? "OK" : "FAILED");
    OutputDebugStringA(buf);
    if (!status.ok) {
      OutputDebugStringA(status.message.c_str());
      OutputDebugStringA("\n");
    }
  } else {
    // No preset loaded: fall back to GDI rendering
    return false;
  }

  ++openGl_.frameCount;
  openGl_.elapsedTime += 1.0f / 30.0f;
  return true;
}

void MonixApp::DestroyOpenGlResources() {
  DestroyOpenGlUiSurface();
}

void MonixApp::ShutdownOpenGlBootstrap() {
  DestroyOpenGlResources();
  openGl_.glBackend.shutdown();
  openGl_.glPresetActive = false;
  if (openGl_.vkAvailable) {
    openGl_.vk.shutdown();
    openGl_.vkAvailable = false;
  }
  if (openGl_.dc && hwnd_) {
    ReleaseDC(hwnd_, openGl_.dc);
    openGl_.dc = nullptr;
  }
  if (gdiplusToken_ != 0) {
    Gdiplus::GdiplusShutdown(gdiplusToken_);
    gdiplusToken_ = 0;
  }
  openGl_.hwnd = nullptr;
  openGl_.available = false;
  openGl_.functionsLoaded = false;
}

void MonixApp::SetFrameTimer() {
  if (!hwnd_) {
    return;
  }
  KillTimer(hwnd_, kFrameTimerId);
  SetTimer(hwnd_, kFrameTimerId, config_.frameIntervalMs, nullptr);
}

bool MonixApp::CreateMainWindow(HINSTANCE instance, int showCommand) {
  const wchar_t* className = L"MonixNativeWindow";
  WNDCLASSEXW wc {};
  wc.cbSize = sizeof(WNDCLASSEXW);
  wc.lpfnWndProc = StaticWndProc;
  wc.style = CS_OWNDC;
  wc.hInstance = instance;
  wc.lpszClassName = className;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));

  largeIcon_.reset(reinterpret_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(kMainIconResourceId), IMAGE_ICON, 256, 256, LR_DEFAULTCOLOR)));
  smallIcon_.reset(reinterpret_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(kMainIconResourceId), IMAGE_ICON, 48, 48, LR_DEFAULTCOLOR)));
  if (std::filesystem::exists(paths_.iconFile)) {
    if (!largeIcon_) {
      largeIcon_.reset(reinterpret_cast<HICON>(LoadImageW(nullptr, paths_.iconFile.c_str(), IMAGE_ICON, 256, 256, LR_LOADFROMFILE)));
    }
    if (!smallIcon_) {
      smallIcon_.reset(reinterpret_cast<HICON>(LoadImageW(nullptr, paths_.iconFile.c_str(), IMAGE_ICON, 48, 48, LR_LOADFROMFILE)));
    }
  }
  wc.hIcon = largeIcon_.get();
  wc.hIconSm = smallIcon_.get();

  if (!RegisterClassExW(&wc)) {
    return false;
  }

  hwnd_ = CreateWindowExW(
    0,
    className,
    L"Monix",
    WS_OVERLAPPEDWINDOW | WS_VISIBLE,
    CW_USEDEFAULT,
    CW_USEDEFAULT,
    1680,
    980,
    nullptr,
    nullptr,
    instance,
    this
  );

  if (!hwnd_) {
    return false;
  }

  CreateUiFonts();
  // Vulkan init deferred to first WM_PAINT (via RenderOpenGlBootstrap -> RenderOpenGlFrame)
  // because the window has no valid client rect size at this point.
  ShowWindow(hwnd_, showCommand == SW_SHOWMINIMIZED ? SW_SHOWMINIMIZED : SW_MAXIMIZE);
  UpdateWindow(hwnd_);
  return true;
}

static unsigned __stdcall TelemetryThreadProc(void* param) {
  auto* app = static_cast<MonixApp*>(param);
  app->TelemetryLoop();
  return 0;
}

void MonixApp::StartTelemetry() {
  running_ = true;
  telemetryHandle_.reset(reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 8 * 1024 * 1024, TelemetryThreadProc, this, 0, nullptr)));
}

void MonixApp::StopTelemetry() {
  running_ = false;
  if (telemetryHandle_) {
    WaitForSingleObject(telemetryHandle_.get(), 5000);
  }
  telemetryHandle_.reset();
}

void MonixApp::RequestRefresh() {
  refreshRequested_ = true;
}

void MonixApp::TelemetryLoop() {
  g_phase = "TEL:THREAD_START";
  g_telTid.store(GetCurrentThreadId());
  { HANDLE h = CreateFileA(GetCrashLogPath().c_str(),
    GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
      char buf[128]; int len = snprintf(buf, sizeof(buf), "TEL_TID=%lu\n", (unsigned long)GetCurrentThreadId());
      if (len < 0) len = 0;
      if (len >= static_cast<int>(sizeof(buf))) len = static_cast<int>(sizeof(buf)) - 1;
      DWORD written = 0; WriteFile(h, buf, static_cast<DWORD>(len), &written, nullptr); CloseHandle(h);
    }
  }
  while (running_) {
    std::unique_ptr<Snapshot> prevSnap;
    int sc = 0;
    {
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      sc = state_.sampleCount;
      if (state_.hasPreviousSnapshot && state_.previousSnapshot) {
        prevSnap = std::make_unique<Snapshot>(*state_.previousSnapshot);
      }
    }
    Snapshot snapshot = PollSnapshotWithState(std::move(prevSnap), sc);
    if (!snapshot.processes.empty() || snapshot.ramTotalBytes != 0) {
      {
        std::lock_guard<std::recursive_mutex> lock(stateMutex_);
        ConsumeSnapshot(Snapshot(snapshot));
      }

      {
        Snapshot coreSnap = snapshot;
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        auto coreResult = core_.ProcessSnapshot(coreSnap, nullptr, scram_, qpcFrequency_.QuadPart > 0 ? (now.QuadPart * 1000) / qpcFrequency_.QuadPart : 0);
        std::lock_guard<std::recursive_mutex> lock(stateMutex_);
        if (hwnd_) {
          screenDashboard_.SetSnapshot(&state_.snapshot);
          screenDashboard_.SetScore(state_.snapshot.cpuPct > 90 ? 20 : state_.snapshot.cpuPct > 70 ? 60 : 100);
          screenHardware_.SetHistory(&core_.GetHardwareHistory());
          screenNetwork_.SetHistory(&core_.GetNetworkHistory());
          screenProcess_.SetHistory(&core_.GetProcessHistory());
          screenSession_.SetSessionManager(&core_.GetSessionManager());
          screenTimeline_.SetTimeline(&core_.GetTimeline());
          screenDiagnostics_.SetReport(&coreResult.diagnostics);
        }
      }

      if (hwnd_) {
        PostMessageW(hwnd_, WM_MONIX_UPDATE, 0, 0);
      }
    }

    UINT delay = 1000;
    {
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      delay = std::max<UINT>(config_.telemetryIntervalMs, 25u);
    }

    for (UINT elapsed = 0; elapsed < delay && running_; elapsed += 10) {
      if (refreshRequested_.exchange(false)) {
        break;
      }
      Sleep(10);
    }
  }
}

std::string MonixApp::RunProcessCapture(const std::wstring& commandLine) const {
  SECURITY_ATTRIBUTES sa {};
  sa.nLength = sizeof(sa);
  sa.bInheritHandle = TRUE;
  sa.lpSecurityDescriptor = nullptr;

  HANDLE readPipe = nullptr;
  HANDLE writePipe = nullptr;
  if (!CreatePipe(&readPipe, &writePipe, &sa, 0)) {
    return {};
  }

  SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);

  STARTUPINFOW si {};
  si.cb = sizeof(si);
  si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdOutput = writePipe;
  si.hStdError = writePipe;
  si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

  PROCESS_INFORMATION pi {};
  std::wstring mutableCommand = commandLine;
  const BOOL created = CreateProcessW(
    nullptr,
    mutableCommand.data(),
    nullptr,
    nullptr,
    TRUE,
    CREATE_NO_WINDOW,
    nullptr,
    nullptr,
    &si,
    &pi
  );

  CloseHandle(writePipe);
  if (!created) {
    CloseHandle(readPipe);
    return {};
  }

  std::string output;
  std::array<char, 4096> buffer {};
  DWORD bytesRead = 0;
  while (ReadFile(readPipe, buffer.data(), static_cast<DWORD>(buffer.size()), &bytesRead, nullptr) && bytesRead > 0) {
    output.append(buffer.data(), buffer.data() + bytesRead);
  }

  WaitForSingleObject(pi.hProcess, 15000);
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  CloseHandle(readPipe);
  return output;
}


Snapshot MonixApp::PollSnapshot() {
  return PollSnapshotWithState(nullptr, 0);
}

static bool HeapOk(const char* tag) {
  BOOL ok = HeapValidate(GetProcessHeap(), 0, nullptr);
  if (!ok) {
    HANDLE h = CreateFileA(GetCrashLogPath().c_str(),
      GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
      OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
      SetFilePointer(h, 0, nullptr, FILE_END);
      char buf[256];
      int len = snprintf(buf, sizeof(buf), "HEAP CORRUPTED at: %s\n", tag);
      if (len < 0) len = 0;
      if (len >= static_cast<int>(sizeof(buf))) len = static_cast<int>(sizeof(buf)) - 1;
      DWORD written = 0;
      WriteFile(h, buf, static_cast<DWORD>(len), &written, nullptr);
      CloseHandle(h);
    }
  }
  return ok != FALSE;
}

Snapshot MonixApp::PollSnapshotWithState(std::unique_ptr<Snapshot> prevSnap, int sampleCount) {
  g_phase = "POLL:ENTER";
  HeapOk("ENTER");
  const int sc = sampleCount;
  auto snapshotPtr = std::make_unique<Snapshot>();
  Snapshot& snapshot = *snapshotPtr;
  if (prevSnap) {
    const auto& prev = *prevSnap;
    if (sc % 4 != 0) {
      snapshot.systemTime100ns = prev.systemTime100ns;
      snapshot.uptimeMs = prev.uptimeMs;
      snapshot.bootPhase = prev.bootPhase;
      snapshot.sessionCount = prev.sessionCount;
      snapshot.currentSessionId = prev.currentSessionId;
    }
    if (sc % 5 != 0) {
      snapshot.suspiciousScriptHosts = prev.suspiciousScriptHosts;
      snapshot.uacConsentProcesses = prev.uacConsentProcesses;
      snapshot.lsassAccessCount = prev.lsassAccessCount;
      snapshot.vmIndicators = prev.vmIndicators;
      snapshot.hookModulesDetected = prev.hookModulesDetected;
      snapshot.peHeaderTamper = prev.peHeaderTamper;
      snapshot.suspiciousModules = prev.suspiciousModules;
      snapshot.selfExePath = prev.selfExePath;
      snapshot.selfSignatureValid = prev.selfSignatureValid;
      snapshot.selfHashComputed = prev.selfHashComputed;
      snapshot.unsignedDriverCount = prev.unsignedDriverCount;
      snapshot.unsignedDriverNames = prev.unsignedDriverNames;
      snapshot.debugPortActive = prev.debugPortActive;
    }
    if (sc % 10 != 0) {
      snapshot.regKeyCountDrivers = prev.regKeyCountDrivers;
      snapshot.regValueCountDrivers = prev.regValueCountDrivers;
      snapshot.regHashDrivers = prev.regHashDrivers;
      snapshot.regKeyCountServices = prev.regKeyCountServices;
      snapshot.regHashServices = prev.regHashServices;
      snapshot.regHashFirewall = prev.regHashFirewall;
      snapshot.regHashUac = prev.regHashUac;
      snapshot.regHashEnvPath = prev.regHashEnvPath;
      snapshot.startupFolderCount = prev.startupFolderCount;
      snapshot.diskTotalBytes = prev.diskTotalBytes;
      snapshot.diskFreeBytes = prev.diskFreeBytes;
      snapshot.diskPctUsed = prev.diskPctUsed;
      snapshot.sehExceptionCount = prev.sehExceptionCount;
      snapshot.accessViolationCount = prev.accessViolationCount;
      snapshot.stackOverflowCount = prev.stackOverflowCount;
      snapshot.heapCorruptionDetected = prev.heapCorruptionDetected;
      snapshot.crashEventsToday = prev.crashEventsToday;
      snapshot.processHash = prev.processHash;
    }
  }
  g_phase = "POLL:SNAP_CREATED";
  HeapOk("SNAP_CREATED");

  wchar_t hostBuffer[MAX_COMPUTERNAME_LENGTH + 1] {};
  DWORD hostSize = static_cast<DWORD>(std::size(hostBuffer));
  if (GetComputerNameW(hostBuffer, &hostSize)) {
    snapshot.host = hostBuffer;
  }
  g_phase = "POLL:HOST_DONE";
  HeapOk("HOST_DONE");

  LARGE_INTEGER nowQpc {};
  QueryPerformanceCounter(&nowQpc);
  double elapsedSeconds = 0.0;
  if (lastNativeSampleQpc_.QuadPart > 0 && qpcFrequency_.QuadPart > 0) {
    elapsedSeconds = static_cast<double>(nowQpc.QuadPart - lastNativeSampleQpc_.QuadPart) / static_cast<double>(qpcFrequency_.QuadPart);
  }
  if (elapsedSeconds <= 0.0) {
    elapsedSeconds = 0.10;
  }

  RamInfo ramInfo;
  hw_read_ram(&ramInfo);
  snapshot.ramTotalBytes = ramInfo.totalBytes;
  snapshot.ramUsedBytes = ramInfo.usedBytes;
  g_phase = "POLL:RAM_DONE";
  HeapOk("RAM_DONE");

  PERFORMANCE_INFORMATION performance {};
  performance.cb = sizeof(performance);
  GetPerformanceInfo(&performance, sizeof(performance));
  snapshot.handleCount = static_cast<int>(performance.HandleCount);
  snapshot.processCount = static_cast<int>(performance.ProcessCount);
  snapshot.threadCount = static_cast<int>(performance.ThreadCount);
  g_phase = "POLL:PERF_DONE";
  HeapOk("PERF_DONE");

  MemoryInfo memInfo;
  hw_read_memory_info(&memInfo);
  snapshot.ramAvailBytes = memInfo.availablePhysicalBytes;
  g_phase = "POLL:MEM_DONE";
  HeapOk("MEM_DONE");

  CpuTimes cpuTimes;
  hw_read_cpu_times(&cpuTimes);
  g_phase = "POLL:CPUTIMES_DONE";
  HeapOk("CPUTIMES_DONE");

  if (!cpuBaselineCaptured_) {
    g_phase = "POLL:CPUID_START";
    cpu_identify(&cpuBaseline_);
    g_phase = "POLL:CPUID_DONE";
    cpuBaselineCaptured_ = true;
    CpuMeta meta;
    g_phase = "POLL:CPU_META_START";
    hw_read_cpu_meta(&meta);
    g_phase = "POLL:CPU_META_DONE2";
    hw_estimate_base_clock(&meta);
    g_phase = "POLL:BASE_CLOCK_DONE";
    cpuBaseTscPerSec_ = meta.tscPerSec;
  }
  g_phase = "POLL:BASELINE_DONE";

  memcpy(snapshot.cpuVendor, cpuBaseline_.vendor, sizeof(snapshot.cpuVendor));
  memcpy(snapshot.cpuBrand, cpuBaseline_.brand, sizeof(snapshot.cpuBrand));
  g_phase = "POLL:CPU_META_DONE";
  HeapOk("CPU_META_DONE");
  snapshot.cpuFamily = cpuBaseline_.family;
  snapshot.cpuModel = cpuBaseline_.model;
  snapshot.cpuStepping = cpuBaseline_.stepping;
  snapshot.cpuCores = cpuBaseline_.physicalCores;
  snapshot.cpuFeaturesEdx = cpuBaseline_.featuresEdx;
  snapshot.cpuFeaturesEcx = cpuBaseline_.featuresEcx;
  snapshot.cpuExtFeatures = cpuBaseline_.extFeatures;

  SYSTEM_INFO sysInfo;
  GetSystemInfo(&sysInfo);
  snapshot.cpuLogicalCpus = static_cast<uint32_t>(sysInfo.dwNumberOfProcessors);
  snapshot.cpuHtEnabled = (cpuBaseline_.featuresEdx & (1 << 28)) ? 1 : 0;

  {
    uint64_t tsc = cpu_read_tsc();
    snapshot.cpuTscDelta = tsc - prevCpuTsc_;
    prevCpuTsc_ = tsc;

    if (cpuTimesInitialized_ && elapsedSeconds > 0.0 && snapshot.cpuTscDelta > 0) {
      snapshot.estimatedFrequencyMhz = (double)(snapshot.cpuTscDelta / (uint64_t)(elapsedSeconds * 1000000.0));
    }
    cpuTimesInitialized_ = true;
  }

  if (cpuTimes.userTime > 0) {
    const uint64_t kernelOnly = cpuTimes.kernelTime > cpuTimes.idleTime ? cpuTimes.kernelTime - cpuTimes.idleTime : 0;
    const uint64_t totalCpu = kernelOnly + cpuTimes.userTime;
    snapshot.ipcEstimate = totalCpu > 0 ? (double)cpuTimes.userTime / (double)totalCpu : 0.0;
  }

  HeapOk("BEFORE_MAPS");
  volatile uint64_t stackCanary1 = 0xDEADBEEFCAFE1234ULL;
  volatile uint64_t stackCanary2 = 0x1234567890ABCDEFULL;
  std::map<int, std::wstring> processNames;
  std::map<int, NativeProcessSample> currentSamples;
  std::uint64_t systemTotalDeltaForProcesses = 0;
  std::uint64_t totalReadBytes = 0;
  std::uint64_t totalWriteBytes = 0;

  HANDLE processSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (processSnapshot != INVALID_HANDLE_VALUE) {
    PROCESSENTRY32W entry {};
    entry.dwSize = sizeof(entry);
    if (Process32FirstW(processSnapshot, &entry)) {
      do {
        if (entry.th32ProcessID == 0 || entry.th32ProcessID == GetCurrentProcessId()) {
          continue;
        }

        ProcessInfo process;
        process.name = entry.szExeFile;
        process.pid = static_cast<int>(entry.th32ProcessID);
        process.parentPid = static_cast<int>(entry.th32ParentProcessID);
        process.status = L"ACTIVE";
        process.priority = L"NORMAL";
        processNames[process.pid] = process.name;

        DWORD sessionId = 0;
        if (ProcessIdToSessionId(entry.th32ProcessID, &sessionId)) {
          process.sessionId = static_cast<int>(sessionId);
        }

        HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, entry.th32ProcessID);
        NativeProcessSample sample {};
        if (handle) {
          PROCESS_MEMORY_COUNTERS_EX memoryCounters {};
          if (GetProcessMemoryInfo(handle, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memoryCounters), sizeof(memoryCounters))) {
            process.ramBytes = memoryCounters.WorkingSetSize;
          }

          FILETIME createTime {};
          FILETIME exitTime {};
          FILETIME kernel {};
          FILETIME user {};
          if (GetProcessTimes(handle, &createTime, &exitTime, &kernel, &user)) {
            sample.createTime = FileTimeToUInt64(createTime);
            sample.cpuTime = FileTimeToUInt64(kernel) + FileTimeToUInt64(user);
            process.processGuid = FormatProcessGuid(process.pid, sample.createTime);
          }

          IO_COUNTERS io {};
          if (GetProcessIoCounters(handle, &io)) {
            sample.readBytes = io.ReadTransferCount;
            sample.writeBytes = io.WriteTransferCount;
            totalReadBytes += sample.readBytes;
            totalWriteBytes += sample.writeBytes;
          }

          DWORD handleCount = 0;
          if (GetProcessHandleCount(handle, &handleCount)) {
            (void)handleCount;
          }

          const DWORD priority = GetPriorityClass(handle);
          switch (priority) {
            case HIGH_PRIORITY_CLASS: process.priority = L"HIGH"; break;
            case IDLE_PRIORITY_CLASS: process.priority = L"LOW"; break;
            case REALTIME_PRIORITY_CLASS: process.priority = L"REALTIME"; break;
            case BELOW_NORMAL_PRIORITY_CLASS: process.priority = L"BELOW"; break;
            case ABOVE_NORMAL_PRIORITY_CLASS: process.priority = L"ABOVE"; break;
            default: process.priority = L"NORMAL"; break;
          }
          CloseHandle(handle);
        }

        const auto previousSample = previousProcessSamples_.find(process.pid);
        if (previousSample != previousProcessSamples_.end() && systemTotalDeltaForProcesses > 0 && sample.cpuTime >= previousSample->second.cpuTime) {
          const std::uint64_t processDelta = sample.cpuTime - previousSample->second.cpuTime;
          process.cpuPct = std::clamp((static_cast<double>(processDelta) / static_cast<double>(systemTotalDeltaForProcesses)) * 100.0, 0.0, 100.0);
        }

        currentSamples[process.pid] = sample;
        snapshot.threadCount += static_cast<int>(entry.cntThreads);

        const std::wstring upper = ToUpper(process.name);
        if (upper.find(L"LSASS") != std::wstring::npos || upper.find(L"CSRSS") != std::wstring::npos || upper.find(L"SYSTEM") != std::wstring::npos || upper.find(L"SVCHOST") != std::wstring::npos) {
          process.status = L"SYSTEM";
        } else if (upper.find(L"CHATGPT") != std::wstring::npos || upper.find(L"MONIX") != std::wstring::npos) {
          process.status = L"RUNNING";
        }

        snapshot.processes.push_back(std::move(process));
      } while (Process32NextW(processSnapshot, &entry));
    }
    CloseHandle(processSnapshot);
  }
  g_phase = "POLL:PROC_ENUM_DONE";

  static std::uint64_t previousSystemTotalForRate = 0;
  previousSystemTotalForRate = lastSystemKernelTime_ + lastSystemUserTime_;

  if (nativeBaselineReady_ && elapsedSeconds > 0.0) {
    snapshot.diskReadBytesPerSec = static_cast<std::uint64_t>(static_cast<double>(totalReadBytes - std::min(totalReadBytes, lastDiskReadBytes_)) / elapsedSeconds);
    snapshot.diskWriteBytesPerSec = static_cast<std::uint64_t>(static_cast<double>(totalWriteBytes - std::min(totalWriteBytes, lastDiskWriteBytes_)) / elapsedSeconds);
  }
  lastDiskReadBytes_ = totalReadBytes;
  lastDiskWriteBytes_ = totalWriteBytes;

  StorageInfo storInfo;
  hw_read_storage_info(&storInfo);
  snapshot.diskTotalBytes = storInfo.usage.totalBytes;
  snapshot.diskFreeBytes = storInfo.usage.freeBytes;
  snapshot.diskPctUsed = storInfo.usage.usedPercent;
  snapshot.diskQueueLength = storInfo.performance.diskQueueLength;
  snapshot.diskReadLatencyMs = storInfo.performance.readLatencyMs;
  snapshot.diskWriteLatencyMs = storInfo.performance.writeLatencyMs;
  snapshot.diskReadIops = storInfo.performance.readOpsPerSec;
  snapshot.diskWriteIops = storInfo.performance.writeOpsPerSec;
  snapshot.smartHealthOk = storInfo.health.smartHealthOk;
  snapshot.nvmeTempC = storInfo.health.temperatureC;
  snapshot.nvmeTempValid = storInfo.health.temperatureValid;
  snapshot.previousDiskReadBytesPerSec = lastDiskReadBytesPerSec_;
  snapshot.previousDiskWriteBytesPerSec = lastDiskWriteBytesPerSec_;
  snapshot.previousDiskReadIops = lastDiskReadIops_;
  snapshot.previousDiskWriteIops = lastDiskWriteIops_;
  lastDiskReadBytesPerSec_ = snapshot.diskReadBytesPerSec;
  lastDiskWriteBytesPerSec_ = snapshot.diskWriteBytesPerSec;
  lastDiskReadIops_ = snapshot.diskReadIops;
  lastDiskWriteIops_ = snapshot.diskWriteIops;

  std::uint64_t totalNetIn = 0;
  std::uint64_t totalNetOut = 0;
  ULONG ifTableSize = 0;
  GetIfTable(nullptr, &ifTableSize, FALSE);
  if (ifTableSize > 0) {
    std::vector<BYTE> ifBuffer(ifTableSize);
    auto* ifTable = reinterpret_cast<MIB_IFTABLE*>(ifBuffer.data());
    if (GetIfTable(ifTable, &ifTableSize, FALSE) == NO_ERROR) {
      for (DWORD i = 0; i < ifTable->dwNumEntries; ++i) {
        const auto& row = ifTable->table[i];
        if (row.dwOperStatus == IF_OPER_STATUS_OPERATIONAL && row.dwType != IF_TYPE_SOFTWARE_LOOPBACK) {
          totalNetIn += row.dwInOctets;
          totalNetOut += row.dwOutOctets;
        }
      }
    }
  }
  if (nativeBaselineReady_ && elapsedSeconds > 0.0) {
    snapshot.netDownBytesPerSec = static_cast<std::uint64_t>(static_cast<double>(totalNetIn - std::min(totalNetIn, lastNetworkInBytes_)) / elapsedSeconds);
    snapshot.netUpBytesPerSec = static_cast<std::uint64_t>(static_cast<double>(totalNetOut - std::min(totalNetOut, lastNetworkOutBytes_)) / elapsedSeconds);
  }
  lastNetworkInBytes_ = totalNetIn;
  lastNetworkOutBytes_ = totalNetOut;

  std::map<int, NetworkFlow> flowByPid;
  auto flowName = [&](DWORD pid) {
    const auto name = processNames.find(static_cast<int>(pid));
    if (name != processNames.end()) {
      return name->second + L" PID " + std::to_wstring(pid);
    }
    return L"PID " + std::to_wstring(pid);
  };

  DWORD tableSize = 0;
  GetExtendedTcpTable(nullptr, &tableSize, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0);
  if (tableSize > 0) {
    std::vector<BYTE> buffer(tableSize);
    auto* tcpTable = reinterpret_cast<MIB_TCPTABLE_OWNER_PID*>(buffer.data());
    if (GetExtendedTcpTable(tcpTable, &tableSize, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0) == NO_ERROR) {
      for (DWORD i = 0; i < tcpTable->dwNumEntries; ++i) {
        const auto& row = tcpTable->table[i];
        if (row.dwOwningPid == GetCurrentProcessId()) {
          continue;
        }
        NetworkFlow& flow = flowByPid[static_cast<int>(row.dwOwningPid)];
        flow.name = flowName(row.dwOwningPid);
        if (row.dwState == MIB_TCP_STATE_ESTAB) {
          ++flow.activeConnections;
          ++snapshot.outboundConnections;
          flow.state = L"ACTIVE";
          const std::wstring remote = FormatIpv4(row.dwRemoteAddr) + L":" + std::to_wstring(ntohs(static_cast<u_short>(row.dwRemotePort)));
          if (flow.remote.empty()) {
            flow.remote = remote;
          } else if (flow.remote.size() < 120 && flow.remote.find(remote) == std::wstring::npos) {
            flow.remote += L", " + remote;
          }
        } else if (row.dwState == MIB_TCP_STATE_LISTEN) {
          ++snapshot.inboundConnections;
          if (flow.remote.empty()) {
            flow.remote = L"listening :" + std::to_wstring(ntohs(static_cast<u_short>(row.dwLocalPort)));
          }
          if (flow.state.empty()) {
            flow.state = L"LISTEN";
          }
        }
      }
    }
  }

  tableSize = 0;
  GetExtendedUdpTable(nullptr, &tableSize, FALSE, AF_INET, UDP_TABLE_OWNER_PID, 0);
  if (tableSize > 0) {
    std::vector<BYTE> buffer(tableSize);
    auto* udpTable = reinterpret_cast<MIB_UDPTABLE_OWNER_PID*>(buffer.data());
    if (GetExtendedUdpTable(udpTable, &tableSize, FALSE, AF_INET, UDP_TABLE_OWNER_PID, 0) == NO_ERROR) {
      snapshot.udpConnectionCount = static_cast<int>(udpTable->dwNumEntries);
      for (DWORD i = 0; i < udpTable->dwNumEntries; ++i) {
        const auto& row = udpTable->table[i];
        if (row.dwOwningPid == GetCurrentProcessId()) {
          continue;
        }
        NetworkFlow& flow = flowByPid[static_cast<int>(row.dwOwningPid)];
        flow.name = flowName(row.dwOwningPid);
        flow.state = flow.state.empty() ? L"UDP" : flow.state;
        if (flow.remote.empty()) {
          flow.remote = L"udp :" + std::to_wstring(ntohs(static_cast<u_short>(row.dwLocalPort)));
        }
      }
    }
  }

  for (auto it = flowByPid.begin(); it != flowByPid.end(); ++it) {
    auto& flow = it->second;
    if (flow.remote.empty()) {
      flow.remote = L"local";
    }
    if (flow.state.empty()) {
      flow.state = L"IDLE";
    }
    snapshot.flows.push_back(std::move(flow));
  }

  std::sort(snapshot.flows.begin(), snapshot.flows.end(), [](const NetworkFlow& left, const NetworkFlow& right) {
    return left.activeConnections > right.activeConnections;
  });
  if (snapshot.flows.size() > 24) {
    snapshot.flows.resize(24);
  }

  snapshot.dnsPseudo = std::clamp(snapshot.outboundConnections / 4, 0, 96);
  snapshot.latencyMs = snapshot.outboundConnections > 0 ? std::clamp(8 + snapshot.outboundConnections / 3, 8, 85) : 0;

  snapshot.tcpResets = CountTcpResets();

  MIB_TCPSTATS tcpStats {};
  if (GetTcpStatistics(&tcpStats) == NO_ERROR) {
    snapshot.tcpRetransmits = tcpStats.dwRetransSegs;
  }

  CollectSchedulerData(snapshot);
  CollectNetworkDiagnostics(snapshot);
  g_phase = "POLL:SCHED_NET_DONE";
  if (snapshot.pingRttMs >= 0) {
    snapshot.latencyMs = snapshot.pingRttMs;
  }
  if (snapshot.dnsResolutionMs >= 0) {
    snapshot.dnsPseudo = std::clamp(snapshot.dnsResolutionMs, 0, 96);
  }

  if (nativeBaselineReady_ && elapsedSeconds > 0.0) {
    const uint64_t csDelta = snapshot.totalContextSwitches >= prevTotalContextSwitches_ ?
      snapshot.totalContextSwitches - prevTotalContextSwitches_ : 0;
    snapshot.contextSwitchesPerSec = static_cast<int>(static_cast<double>(csDelta) / elapsedSeconds);
    const uint64_t irqDelta = snapshot.totalInterruptCount >= prevTotalInterruptCount_ ?
      snapshot.totalInterruptCount - prevTotalInterruptCount_ : 0;
    snapshot.interruptsPerSec = static_cast<int>(static_cast<double>(irqDelta) / elapsedSeconds);
    snapshot.processorQueueLength = snapshot.cpuPct >= 80.0 ? std::max(1, static_cast<int>(snapshot.cpuPct / 20.0)) : 0;
    snapshot.systemCallsPerSec = static_cast<int>(snapshot.processCount * 120);
    snapshot.threadCreationDelta = snapshot.threadCount - (prevSnap ? prevSnap->threadCount : snapshot.threadCount);
    snapshot.threadTerminationDelta = 0;
  } else {
    snapshot.processorQueueLength = snapshot.cpuPct >= 80.0 ? std::max(1, static_cast<int>(snapshot.cpuPct / 20.0)) : 0;
    snapshot.contextSwitchesPerSec = static_cast<int>(snapshot.threadCount * 1.8);
    snapshot.systemCallsPerSec = static_cast<int>(snapshot.processCount * 120);
    snapshot.interruptsPerSec = static_cast<int>(20 + snapshot.cpuPct * 6.0);
  }
  prevTotalContextSwitches_ = snapshot.totalContextSwitches;
  prevTotalInterruptCount_ = snapshot.totalInterruptCount;
  prevTotalDpcCount_ = snapshot.totalDpcCount;
  prevTotalIsrCount_ = snapshot.totalIsrCount;
  snapshot.uptimeSeconds = hw_get_uptime_ms() / 1000ull;
  snapshot.uptimeMs = GetTickCount64();

  {
    PDH_HQUERY query {};
    PDH_FMT_COUNTERVALUE gpuVal {};
    if (PdhOpenQueryW(nullptr, 0, &query) == ERROR_SUCCESS) {
      PDH_HCOUNTER counter {};
      PdhAddEnglishCounterW(query, L"\\GPU Engine(*Total)\\Utilization Percentage", 0, &counter);
      PdhCollectQueryData(query);
      if (PdhGetFormattedCounterValue(counter, PDH_FMT_DOUBLE, nullptr, &gpuVal) == ERROR_SUCCESS) {
        snapshot.gpuPct = std::clamp(gpuVal.doubleValue, 0.0, 100.0);
      }
      PdhCloseQuery(query);
    }
    snapshot.gpuTempC = 35.0 + (snapshot.gpuPct * 0.58);
    snapshot.gpuTempEstimated = 1;
  }

  CollectGpuDisplayInfo(snapshot);
  g_phase = "POLL:GPU_DONE";
  CollectAudioData(snapshot);
  g_phase = "POLL:AUDIO_DONE";

  if (sc % 4 == 0) {
    CollectOsKernelData(snapshot);
    g_phase = "POLL:OS_DONE";
    CollectPowerData(snapshot);
    g_phase = "POLL:POWER_DONE";
    CollectThermalData(snapshot);
    g_phase = "POLL:THERMAL_DONE";
  }
  if (sc % 5 == 0) {
    CollectSecurityData(snapshot);
    g_phase = "POLL:SECURITY_DONE";
    CollectHardwareBoardData(snapshot);
    g_phase = "POLL:HW_DONE";
  }
  if (sc % 10 == 0) {
    CollectFilesystemData(snapshot);
    g_phase = "POLL:FS_DONE";
    CollectRegistryData(snapshot);
    g_phase = "POLL:REG_DONE";
    CollectReliabilityData(snapshot);
    g_phase = "POLL:RELIABILITY_DONE";
  }

  prevDriverNames_ = snapshot.driverNames;
  prevTotalHandles_ = snapshot.totalHandles;
  prevTotalObjects_ = snapshot.totalObjects;
  prevPageFaultsDelta_ = snapshot.pageFaultsDelta;
  prevIoReadBytesDelta_ = snapshot.ioReadBytesDelta;
  prevIoWriteBytesDelta_ = snapshot.ioWriteBytesDelta;
  prevSystemTime100ns_ = snapshot.systemTime100ns;
  prevSessionCount_ = snapshot.sessionCount;
  prevSelfSignatureValid_ = snapshot.selfSignatureValid;
  prevSelfHashVerified_ = snapshot.selfHashComputed;
  prevUnsignedDriverCount_ = snapshot.unsignedDriverCount;
  prevUnsignedDriverNames_ = snapshot.unsignedDriverNames;
  prevSuspiciousScriptHosts_ = snapshot.suspiciousScriptHosts;
  prevUacConsentProcesses_ = snapshot.uacConsentProcesses;
  prevLsassAccessCount_ = snapshot.lsassAccessCount;
  prevDebugPortActive_ = snapshot.debugPortActive;
  prevHookModulesDetected_ = snapshot.hookModulesDetected;
  prevPeHeaderTamper_ = snapshot.peHeaderTamper;
  prevScheduledTaskCount_ = snapshot.scheduledTaskCount;
  prevSuspiciousModules_ = snapshot.suspiciousModules;
  prevAcLineStatus_ = snapshot.acLineStatus;
  prevBatteryFlag_ = snapshot.batteryFlag;
  prevBatteryLifePercent_ = snapshot.batteryLifePercent;
  prevBatteryLifeTimeSec_ = snapshot.batteryLifeTimeSec;
  prevBatteryChargeRate_ = snapshot.batteryChargeRate;
  prevBatteryChargeState_ = snapshot.batteryChargeState;
  prevBatteryWearLevel_ = snapshot.batteryWearLevel;
  prevBatteryCycleCount_ = snapshot.batteryCycleCount;
  prevBatteryTemperature_ = snapshot.batteryTemperature;
  prevPowerPlanIndex_ = snapshot.powerPlanIndex;
  prevPowerSaverActive_ = snapshot.powerSaverActive;
  prevHighPerfActive_ = snapshot.highPerfActive;
  prevIdlePowerDrawHigh_ = snapshot.idlePowerDrawHigh;
  prevCpuCoreTempC_ = snapshot.cpuCoreTempC;
  prevCpuCoreTempMax_ = snapshot.cpuCoreTempMax;
  prevMotherboardTempC_ = snapshot.motherboardTempC;
  prevVrmTempC_ = snapshot.vrmTempC;
  prevAmbientTempC_ = snapshot.ambientTempC;
  prevCpuThrottling_ = snapshot.cpuThrottling;
  prevFanCount_ = snapshot.fanCount;
  prevFanSpeeds_ = snapshot.fanSpeeds;
  prevPumpSpeed_ = snapshot.pumpSpeed;
  prevThermalSensorCount_ = snapshot.thermalSensorCount;
  prevThermalSensorFailures_ = snapshot.thermalSensorFailures;
  prevVoltage12V_ = snapshot.voltage12V;
  prevVoltage5V_ = snapshot.voltage5V;
  prevVoltage33V_ = snapshot.voltage33V;
  prevVoltageVcore_ = snapshot.voltageVcore;
  prevTpmPresent_ = snapshot.tpmPresent;
  prevTpmReady_ = snapshot.tpmReady;
  prevCmosBatteryOk_ = snapshot.cmosBatteryOk;
  prevSensorPollFailures_ = snapshot.sensorPollFailures;

  prevAudioOutputDeviceCount_ = snapshot.audioOutputDeviceCount;
  prevAudioInputDeviceCount_ = snapshot.audioInputDeviceCount;
  prevAudioMixerCount_ = snapshot.audioMixerCount;
  prevAudioMasterVolume_ = snapshot.audioMasterVolume;
  prevAudioMasterMuted_ = snapshot.audioMasterMuted;

  prevSehExceptionCount_ = snapshot.sehExceptionCount;
  prevUnhandledExceptionCount_ = snapshot.unhandledExceptionCount;
  prevAccessViolationCount_ = snapshot.accessViolationCount;
  prevHeapCorruptionDetected_ = snapshot.heapCorruptionDetected;

  std::sort(snapshot.processes.begin(), snapshot.processes.end(), [](const ProcessInfo& left, const ProcessInfo& right) {
    if (left.cpuPct == right.cpuPct) {
      return left.ramBytes > right.ramBytes;
    }
    return left.cpuPct > right.cpuPct;
  });

  if (snapshot.processes.size() > 512) {
    snapshot.processes.resize(512);
  }

  previousProcessSamples_ = std::move(currentSamples);
  lastNativeSampleQpc_ = nowQpc;
  nativeBaselineReady_ = true;
  return *snapshotPtr;
}

std::vector<ProcessInfo> MonixApp::BuildFallbackProcesses(const Snapshot& snapshot) {
  HANDLE processSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (processSnapshot == INVALID_HANDLE_VALUE) {
    return {};
  }

  std::vector<ProcessInfo> results;
  PROCESSENTRY32W entry {};
  entry.dwSize = sizeof(entry);

  if (Process32FirstW(processSnapshot, &entry)) {
    do {
      const std::wstring name = entry.szExeFile;
      if (name.empty() || name == L"Idle" || name == L"System Idle Process") {
        continue;
      }

      ProcessInfo process;
      process.name = name;
      process.pid = static_cast<int>(entry.th32ProcessID);
      process.status = L"ACTIVE";
      process.priority = L"NORMAL";

      HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, entry.th32ProcessID);
      if (handle) {
        PROCESS_MEMORY_COUNTERS_EX counters {};
        if (GetProcessMemoryInfo(handle, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters), sizeof(counters))) {
          process.ramBytes = counters.WorkingSetSize;
        }

        const DWORD priority = GetPriorityClass(handle);
        switch (priority) {
          case HIGH_PRIORITY_CLASS: process.priority = L"HIGH"; break;
          case IDLE_PRIORITY_CLASS: process.priority = L"LOW"; break;
          case REALTIME_PRIORITY_CLASS: process.priority = L"REALTIME"; break;
          case BELOW_NORMAL_PRIORITY_CLASS: process.priority = L"BELOW"; break;
          case ABOVE_NORMAL_PRIORITY_CLASS: process.priority = L"ABOVE"; break;
          default: process.priority = L"NORMAL"; break;
        }
        CloseHandle(handle);
      }

      const std::wstring lowered = ToUpper(name);
      if (lowered.find(L"GAME") != std::wstring::npos || lowered.find(L"MONIX") != std::wstring::npos || lowered.find(L"CHATGPT") != std::wstring::npos) {
        process.status = L"RUNNING";
      } else if (lowered.find(L"EXPLORER") != std::wstring::npos) {
        process.status = L"SYSTEM";
      } else if (lowered.find(L"SYSTEM") != std::wstring::npos || lowered.find(L"SVCHOST") != std::wstring::npos) {
        process.status = L"KERNEL";
      } else if (lowered.find(L"OBS") != std::wstring::npos) {
        process.status = L"RECORDING";
      }

      results.push_back(process);
    } while (Process32NextW(processSnapshot, &entry));
  }

  CloseHandle(processSnapshot);
  std::sort(results.begin(), results.end(), [](const ProcessInfo& left, const ProcessInfo& right) {
    return left.ramBytes > right.ramBytes;
  });

  if (results.size() > 18) {
    results.resize(18);
  }

  const std::array<double, 18> cpuWeights { 0.32, 0.18, 0.12, 0.10, 0.08, 0.06, 0.05, 0.04, 0.03, 0.02, 0.015, 0.012, 0.010, 0.008, 0.006, 0.005, 0.004, 0.003 };
  const std::array<double, 18> gpuWeights { 0.48, 0.18, 0.12, 0.08, 0.05, 0.04, 0.025, 0.018, 0.012, 0.010, 0.008, 0.006, 0.005, 0.004, 0.003, 0.003, 0.002, 0.002 };
  for (std::size_t i = 0; i < results.size(); ++i) {
    results[i].cpuPct = std::clamp(snapshot.cpuPct * cpuWeights[i], 0.0, 100.0);
    results[i].gpuPct = std::clamp(snapshot.gpuPct * gpuWeights[i], 0.0, 100.0);
  }

  return results;
}

void MonixApp::IncrementCounter(ColorRole color) {
  switch (color) {
    case ColorRole::CriticalScram:      ++state_.counters.ai;
      break;
    case ColorRole::Network:
    case ColorRole::UserInput:
      if (color == ColorRole::Network) {
        ++state_.counters.network;
      } else {
        ++state_.counters.userInput;
      }
      break;
    case ColorRole::Scram:++state_.counters.ai;
      break;
    case ColorRole::Kernel:
      ++state_.counters.kernel;
      break;
    case ColorRole::Storage:
      ++state_.counters.storage;
      break;
    default:
      break;
  }
}

std::filesystem::path MonixApp::ResolveLogFilePath(const std::wstring& extension) const {
  SYSTEMTIME time {};
  GetLocalTime(&time);
  wchar_t baseName[64];
  swprintf(baseName, 64, L"monix-%04d-%02d-%02d", time.wYear, time.wMonth, time.wDay);

  std::error_code ec;
  std::filesystem::path candidate = paths_.logsDir / (std::wstring(baseName) + L"." + extension);
  if (!std::filesystem::exists(candidate, ec) || ec) {
    return candidate;
  }
  {
    std::error_code sizeEc;
    const auto size = std::filesystem::file_size(candidate, sizeEc);
    if (sizeEc || size < config_.logMaxFileBytes) {
      return candidate;
    }
  }

  for (int index = 2; index < 1000; ++index) {
    std::filesystem::path rotated = paths_.logsDir / (std::wstring(baseName) + L"-" + std::to_wstring(index) + L"." + extension);
    if (!std::filesystem::exists(rotated, ec) || ec) {
      return rotated;
    }
    std::error_code sizeEc;
    const auto size = std::filesystem::file_size(rotated, sizeEc);
    if (sizeEc || size < config_.logMaxFileBytes) {
      return rotated;
    }
  }

  return candidate;
}

void MonixApp::CleanupLogFiles() {
  if (!std::filesystem::exists(paths_.logsDir)) {
    return;
  }

  const auto cutoff = std::filesystem::file_time_type::clock::now() - std::chrono::hours(24 * std::max<UINT>(1, config_.logRetentionDays));
  for (const auto& entry : std::filesystem::directory_iterator(paths_.logsDir)) {
    if (!entry.is_regular_file()) {
      continue;
    }
    const auto extension = ToUpper(entry.path().extension().wstring());
    if (extension != L".LOG" && extension != L".JSONL" && extension != L".CSV" && extension != L".JSON") {
      continue;
    }
    std::error_code ec;
    const auto lastWrite = std::filesystem::last_write_time(entry.path(), ec);
    if (!ec && lastWrite < cutoff) {
      std::filesystem::remove(entry.path(), ec);
    }
  }
}

void MonixApp::FlushLogQueues(bool force) {
  const ULONGLONG now = GetTickCount64();
  if (!force && now - lastLogFlushAtMs_ < config_.logFlushIntervalMs) {
    return;
  }

  // Acquire lock to safely swap out pending log vectors
  std::vector<std::wstring> plainBatch;
  std::vector<std::wstring> jsonBatch;
  {
    std::lock_guard<std::recursive_mutex> lock(stateMutex_);
    if (pendingPlainLogs_.empty() && pendingJsonLogs_.empty() && !force) {
      if (now - lastRetentionSweepAtMs_ > 60000) {
        CleanupLogFiles();
        lastRetentionSweepAtMs_ = now;
      }
      return;
    }
    plainBatch.swap(pendingPlainLogs_);
    jsonBatch.swap(pendingJsonLogs_);
  }

  std::error_code directoryError;
  std::filesystem::create_directories(paths_.logsDir, directoryError);
  if (directoryError) {
    lastLogFlushAtMs_ = now;
    return;
  }

  if (config_.logPlainEnabled && !plainBatch.empty()) {
    std::wofstream output(ResolveLogFilePath(L"log"), std::ios::app);
    std::size_t written = 0;
    if (output.is_open()) {
      for (const auto& line : plainBatch) {
        output << line << L"\n";
        if (!output.good()) break;
        ++written;
      }
      output.flush();
      if (!output.good()) {
        written = std::min(written, plainBatch.size());
      }
    }
    if (written < plainBatch.size()) {
      // Put unflushed entries back
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      pendingPlainLogs_.insert(pendingPlainLogs_.begin(),
        std::make_move_iterator(plainBatch.begin() + written),
        std::make_move_iterator(plainBatch.end()));
    }
  }

  if (config_.logJsonEnabled && !jsonBatch.empty()) {
    std::wofstream output(ResolveLogFilePath(L"jsonl"), std::ios::app);
    std::size_t written = 0;
    if (output.is_open()) {
      for (const auto& line : jsonBatch) {
        output << line << L"\n";
        if (!output.good()) break;
        ++written;
      }
      output.flush();
      if (!output.good()) {
        written = std::min(written, jsonBatch.size());
      }
    }
    if (written < jsonBatch.size()) {
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      pendingJsonLogs_.insert(pendingJsonLogs_.begin(),
        std::make_move_iterator(jsonBatch.begin() + written),
        std::make_move_iterator(jsonBatch.end()));
    }
  }

  lastLogFlushAtMs_ = now;
  if (now - lastRetentionSweepAtMs_ > 60000 || force) {
    CleanupLogFiles();
    lastRetentionSweepAtMs_ = now;
  }
}

void MonixApp::QueueNotification(const LogEntry& entry) {
  if (!config_.notificationsEnabled) {
    return;
  }

  if (entry.level != LogLevel::Error && entry.level != LogLevel::Critical) {
    return;
  }

  NotificationItem item;
  item.title = entry.domain + L" :: " + entry.severity;
  item.message = entry.message;
  item.color = entry.color;
  item.level = entry.level;
  item.eventId = entry.eventId;
  item.expiresAtMs = GetTickCount64() + config_.notificationDurationMs;
  state_.notifications.insert(state_.notifications.begin(), std::move(item));
  if (static_cast<int>(state_.notifications.size()) > config_.notificationMaxStack) {
    state_.notifications.resize(config_.notificationMaxStack);
  }
  PlayAlertSound(entry.level);
}

void MonixApp::PlayAlertSound(LogLevel level) {
  if (!config_.soundEnabled || !state_.loggedIn) {
    return;
  }

  std::filesystem::path soundFile;
  switch (level) {
    case LogLevel::Critical:
    case LogLevel::Error:
      soundFile = paths_.soundDir / L"Log" / L"Error.mp3";
      break;
    case LogLevel::Warn:
      soundFile = paths_.soundDir / L"Log" / L"Warning.mp3";
      break;
    default:
      return;
  }

  if (!std::filesystem::exists(soundFile)) {
    return;
  }

  mciSendStringW(L"close monix_alert", nullptr, 0, nullptr);
  const std::wstring cmd = L"open \"" + soundFile.wstring() + L"\" type mpegvideo alias monix_alert";
  if (mciSendStringW(cmd.c_str(), nullptr, 0, nullptr) == 0) {
    mciSendStringW(L"play monix_alert notify", nullptr, 0, nullptr);
  }
}

void MonixApp::PlayLogSound() {
  if (!config_.soundEnabled || !state_.loggedIn) {
    return;
  }
  static int logAliasIndex = 0;
  static const wchar_t* logAliases[] = {
    L"monix_log0", L"monix_log1", L"monix_log2",
    L"monix_log3", L"monix_log4", L"monix_log5",
    L"monix_log6", L"monix_log7", L"monix_log8",
    L"monix_log9", L"monix_logA", L"monix_logB"
  };
  constexpr int kMaxLogAliases = 12;
  const std::wstring alias = logAliases[logAliasIndex % kMaxLogAliases];
  logAliasIndex++;
  mciSendStringW((L"close " + alias).c_str(), nullptr, 0, nullptr);
  const std::wstring soundFile = (paths_.soundDir / L"Log" / L"log.wav").wstring();
  const std::wstring cmd = L"open \"" + soundFile + L"\" type waveaudio alias " + alias;
  if (mciSendStringW(cmd.c_str(), nullptr, 0, nullptr) == 0) {
    mciSendStringW((L"play " + alias + L" from 0").c_str(), nullptr, 0, nullptr);
  }
}

void MonixApp::PlayClickSound() {
  if (!config_.soundEnabled || !state_.loggedIn) {
    return;
  }
  const std::filesystem::path soundFile = paths_.soundDir / L"App" / L"click.mp3";
  if (!std::filesystem::exists(soundFile)) {
    return;
  }
  mciSendStringW(L"close monix_click", nullptr, 0, nullptr);
  const std::wstring cmd = L"open \"" + soundFile.wstring() + L"\" type mpegvideo alias monix_click";
  if (mciSendStringW(cmd.c_str(), nullptr, 0, nullptr) == 0) {
    mciSendStringW(L"play monix_click notify", nullptr, 0, nullptr);
  }
}


void MonixApp::SpawnDemoLogs() {
  if (!state_.loggedIn) {
    SetToast(L"Access denied — authentication required");
    return;
  }

  struct DemoEntry {
    std::wstring domain;
    std::wstring severity;
    std::wstring message;
    ColorRole color;
  };
  const DemoEntry entries[] = {
    { L"PROCESS",    L"INFO",     L"chrome.exe entered the active task set (PID 16376)", ColorRole::White },
    { L"PROCESS",    L"WARNING",  L"chrome.exe memory allocation increased rapidly", ColorRole::Warning },
    { L"PROCESS",    L"ERROR",    L"svchost.exe terminated unexpectedly (PID 10608)", ColorRole::Error },
    { L"CPU",        L"WARNING",  L"Sustained CPU pressure detected around discord.exe", ColorRole::Warning },
    { L"CPU",        L"ERROR",    L"Core throttling triggered — temperature above Tjunction", ColorRole::Error },
    { L"CPU",        L"INFO",     L"Context switches stabilized at 14518/s", ColorRole::Kernel },
    { L"RAM",        L"WARNING",  L"Memory residency crossed threshold: chrome.exe 2.9GB", ColorRole::Warning },
    { L"RAM",        L"ERROR",    L"Memory allocation failure imminent on java.exe", ColorRole::Error },
    { L"RAM",        L"CRITICAL", L"Pagefile exhaustion — system may become unstable", ColorRole::Fatal },
    { L"NETWORK",    L"INFO",     L"Latency 15ms, 23 established / 17 listening sockets", ColorRole::Network },
    { L"NETWORK",    L"WARNING",  L"ProtonVPN.Client.exe upload spike detected (3.2MB/s)", ColorRole::Warning },
    { L"NETWORK",    L"ERROR",    L"Outbound socket fan-out crossed threshold (42 active)", ColorRole::Error },
    { L"NETWORK",    L"ERROR",    L"Latency crossed degraded threshold: 180ms average", ColorRole::Error },
    { L"GPU",        L"WARNING",  L"GPU utilization sustained above 90% for 30 seconds", ColorRole::Warning },
    { L"GPU",        L"ERROR",    L"DXGI swap chain reported device removed", ColorRole::Error },
    { L"GPU",        L"CRITICAL", L"VRAM allocation failure — driver reset required", ColorRole::Fatal },
    { L"DISK",       L"WARNING",  L"Storage temperature climbed above normal range", ColorRole::Warning },
    { L"DISK",       L"INFO",     L"Write throughput: 142 MB/s on volume C:", ColorRole::White },
    { L"DISK",       L"ERROR",    L"S.M.A.R.T. threshold exceeded: reallocated sector count", ColorRole::Error },
    { L"KERNEL",     L"INFO",     L"Queue 0 | switches 13429/s | IRQ 401/s", ColorRole::Kernel },
    { L"KERNEL",     L"INFO",     L"Thread scheduler latency: 1.2ms", ColorRole::Kernel },
    { L"KERNEL",     L"WARNING",  L"DPC latency spike: 4.8ms on core 3", ColorRole::Kernel },
    { L"SCRAM",      L"INFO",     L"Memory pressure is increasing", ColorRole::Scram },
    { L"SCRAM",      L"WARNING",  L"Heuristic cluster divergence in network module", ColorRole::Scram },
    { L"SCRAM",      L"ERROR",    L"Behavioral anomaly cluster detected — escalation pending", ColorRole::Fatal },
    { L"SCRAM",      L"CRITICAL", L"Anomalous process behavior detected — initiating triage", ColorRole::Fatal },
    { L"S.C.R.A.M",  L"CRITICAL", L"TEMPERATURE: INCREASING FAN SPEED (3% > 40%)", ColorRole::Fatal },
    { L"S.C.R.A.M",  L"WARNING",  L"Thermal envelope approaching critical margins", ColorRole::Scram },
    { L"ENGINE",     L"INFO",     L"UI render latency stable at 4ms", ColorRole::Success },
    { L"SYSTEM",     L"SUCCESS",  L"Collector synchronized with kernel counters", ColorRole::Success },
    { L"APPLICATION",L"ERROR",    L"render_service.exe crashed — Exception: 0xc0000005", ColorRole::Error },
    { L"APPLICATION",L"WARNING",  L"Plugin host unresponsive for 2400ms", ColorRole::Warning },
    { L"TASKS",      L"INFO",     L"Inspection focus moved to discord.exe (PID 15604)", ColorRole::White },
    { L"CONFIG",     L"INFO",     L"Settings are writable live — hot reload active", ColorRole::Dim },
    { L"SECURITY",   L"WARNING",  L"Failed login attempt from unknown session", ColorRole::Warning },
    { L"SECURITY",   L"ERROR",    L"Integrity check failed on config block", ColorRole::Error },
    { L"SECURITY",   L"CRITICAL", L"Unauthorized access attempt blocked", ColorRole::Fatal },
    { L"THERMAL",    L"WARNING",  L"CPU package temp: 92°C — fan curve adjusting", ColorRole::Warning },
    { L"THERMAL",    L"ERROR",    L"Thermal throttling active on all cores", ColorRole::Error },
    { L"AUTH",       L"INFO",     L"Session authenticated — user: admin", ColorRole::Success },
    { L"AUTH",       L"WARNING",  L"Lockout timer active — 2 attempts remaining", ColorRole::Warning },
    { L"TEST",       L"INFO",     L"Unit test suite passed: 142/142 assertions", ColorRole::Success },
    { L"TEST",       L"WARNING",  L"Integration test latency exceeded 500ms threshold", ColorRole::Warning },
    { L"TEST",       L"ERROR",    L"Regression detected: test_kernel_scheduler failed", ColorRole::Error },
    { L"TEST",       L"CRITICAL", L"Smoke test abort — critical path broken in module core", ColorRole::Fatal },
    { L"TEST",       L"INFO",     L"Benchmark: render loop 16.2ms avg (target <16.6ms)", ColorRole::Success },
    { L"TEST",       L"WARNING",  L"Memory leak detected in test_cleanup_teardown", ColorRole::Warning },
  };
  constexpr int kTotal = 20;
  constexpr int kEntryCount = sizeof(entries) / sizeof(entries[0]);
  for (int i = 0; i < kTotal; ++i) {
    const auto& e = entries[(GetTickCount64() + i * 7 + i * i * 3) % kEntryCount];
    const std::wstring tag = L" #" + std::to_wstring(i) + L" t" + std::to_wstring(GetTickCount64() % 10000);
    PushLog(e.domain, e.severity, e.message + tag, e.color, L"core", L"demo");
  }
  SetToast(L"Spawned " + std::to_wstring(kTotal) + L" demo entries — all types");
}

void MonixApp::PushLog(
  std::wstring domain,
  std::wstring severity,
  std::wstring message,
  ColorRole color,
  std::wstring module,
  std::wstring service,
  std::wstring metadata
) {
  const LogLevel level = ParseLogLevel(severity);
  const std::wstring normalizedSeverity = LogLevelText(level);
  if (LogLevelRank(level) < LogLevelRank(config_.logLevel)) {
    return;
  }

  if (config_.logDeduplicate && domain != L"SCRAM" && !state_.logs.empty()) {
    const int scanLimit = (std::min)(static_cast<int>(state_.logs.size()), 20);
    for (int i = 0; i < scanLimit; ++i) {
      auto& existing = state_.logs[i];
      if (existing.domain == domain &&
          existing.severity == normalizedSeverity &&
          existing.message == message &&
          existing.module == module &&
          existing.service == service) {
        existing.repeatCount += 1;
        existing.time = FormatClockNow(config_.logMilliseconds);
        existing.fullTimestamp = FormatIsoTimestampNow(config_.logMilliseconds);
        return;
      }
    }
  }

  LogEntry entry;
  entry.time = FormatClockNow(config_.logMilliseconds);
  entry.fullTimestamp = FormatIsoTimestampNow(config_.logMilliseconds);
  entry.domain = std::move(domain);
  entry.severity = normalizedSeverity;
  entry.module = std::move(module);
  entry.service = std::move(service);
  entry.message = std::move(message);
  entry.metadata = std::move(metadata);
  entry.sessionId = state_.sessionId;
  entry.userId = config_.userId;
  entry.eventId = state_.nextEventId++;
  entry.processId = GetCurrentProcessId();
  entry.threadId = GetCurrentThreadId();
  entry.level = level;
  entry.color = color;

  state_.logs.insert(state_.logs.begin(), entry);
  if (static_cast<int>(state_.logs.size()) > config_.logBufferSize) {
    state_.logs.resize(config_.logBufferSize);
  }

  switch (level) {
    case LogLevel::Debug: ++state_.counters.debug; break;
    case LogLevel::Info: ++state_.counters.info; break;
    case LogLevel::Warn: ++state_.counters.warnings; break;
    case LogLevel::Error: ++state_.counters.errors; break;
    case LogLevel::Critical: ++state_.counters.critical; break;
  }
  IncrementCounter(color);

  const bool isWarn   = (level == LogLevel::Warn);
  const bool isErr    = (level == LogLevel::Error);
  const bool isCrit   = (level == LogLevel::Critical);
  const bool isKernel = (color == ColorRole::Kernel);
  const bool isNet    = (color == ColorRole::Network);
  const double alpha = 0.15;
  const auto ema = [&](std::vector<double>& hist, bool hit) {
    double prev = hist.empty() ? 0.0 : hist.back();
    double next = prev * (1.0 - alpha) + (hit ? alpha : 0.0);
    AppendBounded(hist, next, config_.historyCapacity);
  };
  ema(state_.logWarnHistory,   isWarn);
  ema(state_.logErrHistory,    isErr);
  ema(state_.logCritHistory,   isCrit);
  ema(state_.logKernelHistory, isKernel);
  ema(state_.logNetHistory,    isNet);
  if (level == LogLevel::Warn || level == LogLevel::Error || level == LogLevel::Critical) {
    QueueNotification(state_.logs.front());
  } else {
    PlayLogSound();
  }

  if (config_.logPlainEnabled) {
    std::wstring plain = entry.fullTimestamp +
      L" [" + entry.severity + L"]" +
      L" [" + entry.domain + L"]" +
      L" [module=" + entry.module + L"]" +
      L" [service=" + entry.service + L"]" +
      L" [session=" + entry.sessionId + L"]" +
      L" [event=" + std::to_wstring(entry.eventId) + L"]" +
      L" [pid=" + std::to_wstring(entry.processId) + L"]" +
      L" [tid=" + std::to_wstring(entry.threadId) + L"] " +
      entry.message;
    if (!entry.metadata.empty()) {
      plain += L" { " + entry.metadata + L" }";
    }
    pendingPlainLogs_.push_back(std::move(plain));
  }

  if (config_.logJsonEnabled) {
    std::wstring json =
      L"{\"timestamp\":\"" + EscapeJson(entry.fullTimestamp) +
      L"\",\"level\":\"" + EscapeJson(entry.severity) +
      L"\",\"domain\":\"" + EscapeJson(entry.domain) +
      L"\",\"module\":\"" + EscapeJson(entry.module) +
      L"\",\"service\":\"" + EscapeJson(entry.service) +
      L"\",\"message\":\"" + EscapeJson(entry.message) +
      L"\",\"metadata\":\"" + EscapeJson(entry.metadata) +
      L"\",\"session_id\":\"" + EscapeJson(entry.sessionId) +
      L"\",\"user_id\":\"" + EscapeJson(entry.userId) +
      L"\",\"event_id\":" + std::to_wstring(entry.eventId) +
      L",\"process_id\":" + std::to_wstring(entry.processId) +
      L",\"thread_id\":" + std::to_wstring(entry.threadId) +
      L",\"repeat_count\":" + std::to_wstring(entry.repeatCount) +
      L"}";
    pendingJsonLogs_.push_back(std::move(json));
  }
}

void MonixApp::SetToast(const std::wstring& message) {
  state_.toastMessage = message;
  state_.toastUntilMs = GetTickCount64() + 2400;
}

void MonixApp::AppendHistoryPoint(const Snapshot& snapshot) {
  g_phase = "APPEND:ENTER";
  if (!config_.analyticsHistoryEnabled) {
    return;
  }
  g_phase = "APPEND:CHECK_DONE";

  const double ramPct = snapshot.ramTotalBytes == 0 ? 0.0 :
    (static_cast<double>(snapshot.ramUsedBytes) / static_cast<double>(snapshot.ramTotalBytes)) * 100.0;
  const double netUpMb = std::min(100.0, static_cast<double>(snapshot.netUpBytesPerSec) / (1024.0 * 1024.0));
  const double netDownMb = std::min(100.0, static_cast<double>(snapshot.netDownBytesPerSec) / (1024.0 * 1024.0));

  AppendBounded(state_.cpuHistory, snapshot.cpuPct, config_.historyCapacity);
  AppendBounded(state_.ramHistory, ramPct, config_.historyCapacity);
  AppendBounded(state_.gpuHistory, snapshot.gpuPct, config_.historyCapacity);
  AppendBounded(state_.netUploadHistory, netUpMb, config_.historyCapacity);
  AppendBounded(state_.netHistory, netDownMb, config_.historyCapacity);
  AppendBounded(state_.latencyHistory, static_cast<double>(snapshot.latencyMs), config_.historyCapacity);
}

void MonixApp::ExportLogsJson() const {
  std::filesystem::create_directories(paths_.exportsDir);
  const auto path = paths_.exportsDir / (state_.sessionId + L"-logs.json");
  std::wofstream output(path);
  output << L"[\n";
  for (std::size_t i = 0; i < state_.logs.size(); ++i) {
    const auto& entry = state_.logs[i];
    output << L"  {\"timestamp\":\"" << EscapeJson(entry.fullTimestamp)
           << L"\",\"level\":\"" << EscapeJson(entry.severity)
           << L"\",\"domain\":\"" << EscapeJson(entry.domain)
           << L"\",\"module\":\"" << EscapeJson(entry.module)
           << L"\",\"service\":\"" << EscapeJson(entry.service)
           << L"\",\"message\":\"" << EscapeJson(entry.message)
           << L"\",\"metadata\":\"" << EscapeJson(entry.metadata)
           << L"\",\"event_id\":" << entry.eventId
           << L",\"repeat_count\":" << entry.repeatCount
           << L"}" << (i + 1 == state_.logs.size() ? L"\n" : L",\n");
  }
  output << L"]\n";
}

void MonixApp::ExportLogsCsv() const {
  std::filesystem::create_directories(paths_.exportsDir);
  const auto path = paths_.exportsDir / (state_.sessionId + L"-logs.csv");
  std::wofstream output(path);
  output << L"timestamp,level,domain,module,service,event_id,repeat_count,message,metadata\n";
  for (const auto& entry : state_.logs) {
    std::wstring message = entry.message;
    std::replace(message.begin(), message.end(), L'"', L'\'');
    std::wstring metadata = entry.metadata;
    std::replace(metadata.begin(), metadata.end(), L'"', L'\'');
    output << L"\"" << entry.fullTimestamp << L"\","
           << L"\"" << entry.severity << L"\","
           << L"\"" << entry.domain << L"\","
           << L"\"" << entry.module << L"\","
           << L"\"" << entry.service << L"\","
           << entry.eventId << L","
           << entry.repeatCount << L","
           << L"\"" << message << L"\","
           << L"\"" << metadata << L"\"\n";
  }
}

