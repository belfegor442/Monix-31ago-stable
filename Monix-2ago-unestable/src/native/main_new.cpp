#include "MonixApp_full.hpp"
#include "MonixAppHelpers_full.hpp"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
  HMODULE user32 = GetModuleHandleW(L"user32.dll");
  if (user32) {
    using SetDpiAwarenessContextFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
    auto pSetDpiAwarenessContext = reinterpret_cast<SetDpiAwarenessContextFn>(
      GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
    if (pSetDpiAwarenessContext) {
      pSetDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    } else {
      HMODULE shcore = LoadLibraryW(L"shcore.dll");
      if (shcore) {
        using SetProcessDpiAwarenessFn = HRESULT(WINAPI*)(int);
        auto pSetDpi = reinterpret_cast<SetProcessDpiAwarenessFn>(
          GetProcAddress(shcore, "SetProcessDpiAwareness"));
        if (pSetDpi) {
          pSetDpi(2);
        }
        FreeLibrary(shcore);
      } else {
        SetProcessDPIAware();
      }
    }
  }
  MonixApp app;
  bool testMode = false;
  bool testVulkanMode = false;
  bool captureMode = false;
  bool compareMode = false;
  std::wstring referenceDir;
  bool runtimeStateMode = false;
  std::wstring retroarchSnapshot;
  bool regressionTestMode = false;
  std::wstring regressionPresetsDir;
  int regressionFrames = 3;
  for (int i = 1; i < __argc; i++) {
    if (wcscmp(__wargv[i], L"--test") == 0 || wcscmp(__wargv[i], L"-test") == 0) testMode = true;
    if (wcscmp(__wargv[i], L"--test-vulkan") == 0 || wcscmp(__wargv[i], L"-test-vulkan") == 0) testVulkanMode = true;
    if (wcscmp(__wargv[i], L"--capture") == 0 || wcscmp(__wargv[i], L"-capture") == 0) captureMode = true;
    if (wcscmp(__wargv[i], L"--compare") == 0 || wcscmp(__wargv[i], L"-compare") == 0) compareMode = true;
    if ((wcscmp(__wargv[i], L"--reference") == 0 || wcscmp(__wargv[i], L"-reference") == 0) && i + 1 < __argc) {
      referenceDir = __wargv[++i];
    }
    if (wcscmp(__wargv[i], L"--runtime-state") == 0 || wcscmp(__wargv[i], L"-runtime-state") == 0) runtimeStateMode = true;
    if ((wcscmp(__wargv[i], L"--retroarch-snapshot") == 0 || wcscmp(__wargv[i], L"-retroarch-snapshot") == 0) && i + 1 < __argc) {
      retroarchSnapshot = __wargv[++i];
    }
    if (wcscmp(__wargv[i], L"--regression-test") == 0 || wcscmp(__wargv[i], L"-regression-test") == 0) regressionTestMode = true;
    if ((wcscmp(__wargv[i], L"--presets-dir") == 0 || wcscmp(__wargv[i], L"-presets-dir") == 0) && i + 1 < __argc) {
      regressionPresetsDir = __wargv[++i];
    }
    if ((wcscmp(__wargv[i], L"--frames") == 0 || wcscmp(__wargv[i], L"-frames") == 0) && i + 1 < __argc) {
      regressionFrames = _wtoi(__wargv[++i]);
    }
  }
  if (testMode) {
    app.SetTestMode();
    extern void runCompilationPipelineTests();
    runCompilationPipelineTests();
    extern void runMegadrivePresetTests();
    runMegadrivePresetTests();
    return 0;
  }
  if (testVulkanMode) {
    extern int runVulkanRuntimeTests(HINSTANCE instance);
    return runVulkanRuntimeTests(instance);
  }
  if (captureMode || compareMode) {
    app.SetParityMode(captureMode, compareMode, referenceDir);
  }
  if (runtimeStateMode) {
    app.SetRuntimeStateMode(true, retroarchSnapshot);
  }
  if (regressionTestMode) {
    app.SetRegressionTestMode(true, regressionPresetsDir, regressionFrames);
  }
  return app.Run(instance, showCommand);
}
