#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>

#include "MonixApp.hpp"
#include "config/MonixConfig.hpp"
#include "themes/CoreMonitor/CoreMonitorTheme.hpp"
#include "app/bootstrap/AppConstants.hpp"
#include "app/bootstrap/CliParser.hpp"
#include "platform/win32/DpiSetup.hpp"
#include "crash/CrashHandler.hpp"
#include "core/StringUtils.hpp"
#include "core/FileUtils.hpp"
#include "shader/preprocessing/GlslPreprocessor.hpp"
#include "shader/preset_parser/GlslpPresetParser.hpp"
#include "logging/history/LogHistoryLoader.hpp"
#include "settings/SettingHelpers.hpp"
#include "renderer_vk/test_runner.hpp"
#include "ui/FontManager.hpp"
#include "app/lifecycle/RendererBootstrap.hpp"
#include "platform/win32/WindowFactory.hpp"

using namespace monix;

namespace monix::kernel {
int RunKernelSelfTests(bool includeSlowTests);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
  monix::tests::resetTrace();
  monix::tests::traceStage("wWinMain: entered");
  monix::tests::traceStage("DPI setup: begin");
  monix::SetupDpiAwareness();
  monix::tests::traceStage("DPI setup: complete");
  monix::tests::traceStage("CLI parsing: begin");
  auto cli = monix::ParseCliArgs(__argc, __wargv);
  monix::tests::traceStage("CLI parsing: complete");
  if (cli.visualReferenceMode) {
    const auto paths = monix::ResolveAppPaths();
    std::filesystem::path outputPath = cli.visualReferencePath.empty()
      ? paths.rootDir / "build" / "reference-review" / "monix-reference.png"
      : std::filesystem::path(cli.visualReferencePath);
    if (outputPath.is_relative()) outputPath = paths.rootDir / outputPath;
    return monix::ui::CoreMonitorTheme::SaveVisualReference(paths.rootDir, outputPath) ? 0 : 1;
  }

  if (cli.testCoreExtendedMode) {
    return monix::kernel::RunKernelSelfTests(true);
  }
  if (cli.testCoreMode) {
    return monix::kernel::RunKernelSelfTests(false);
  }
  if (cli.testMode) {
    monix::tests::traceStage("--test: entered");
    extern void runCompilationPipelineTests();
    monix::tests::traceStage("pipeline runner: begin");
    runCompilationPipelineTests();
    monix::tests::traceStage("pipeline runner: complete");
    const int pipelineFailures = monix::tests::failedCount();
    extern void runMegadrivePresetTests();
    monix::tests::traceStage("Mega Drive runner: begin");
    runMegadrivePresetTests();
    monix::tests::traceStage("Mega Drive runner: complete");
    const int legacyFailures = pipelineFailures + monix::tests::failedCount();
    extern int runDoctestTests();
    monix::tests::traceStage("doctest runner: begin");
    const int doctestFailures = runDoctestTests();
    monix::tests::traceStage("doctest runner: complete");
    return legacyFailures + doctestFailures;
  }
  if (cli.testVulkanMode) {
    monix::tests::traceStage("--test-vulkan: entered");
    extern int runVulkanRuntimeTests(HINSTANCE instance);
    const int result = runVulkanRuntimeTests(instance);
    monix::tests::traceStage("--test-vulkan: complete");
    return result;
  }
  MonixApp app;
  if (cli.captureMode || cli.compareMode) {
    app.SetParityMode(cli.captureMode, cli.compareMode, cli.referenceDir);
  }
  if (cli.runtimeStateMode) {
    app.SetRuntimeStateMode(true, cli.retroarchSnapshotPath);
  }
  if (cli.regressionTestMode) {
    app.SetRegressionTestMode(true, cli.presetsDir, cli.frames);
  }
  return app.Run(instance, showCommand);
}