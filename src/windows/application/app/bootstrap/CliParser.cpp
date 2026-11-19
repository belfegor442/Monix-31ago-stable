#include "CliParser.hpp"

#include <cwchar>
#include <cstdlib>

namespace monix {

CliArgs ParseCliArgs(int argc, wchar_t** argv) {
  CliArgs args;
  // A consumed option value must never be reconsidered as another option.
  for (int i = 1; i < argc; i++) {
    if (wcscmp(argv[i], L"--test") == 0 || wcscmp(argv[i], L"-test") == 0) {
      args.testMode = true;
    } else if (wcscmp(argv[i], L"--test-vulkan") == 0 || wcscmp(argv[i], L"-test-vulkan") == 0) {
      args.testVulkanMode = true;
    } else if (wcscmp(argv[i], L"--test-core-extended") == 0 || wcscmp(argv[i], L"-test-core-extended") == 0) {
      args.testCoreExtendedMode = true;
    } else if (wcscmp(argv[i], L"--test-core") == 0 || wcscmp(argv[i], L"-test-core") == 0) {
      args.testCoreMode = true;
    } else if (wcscmp(argv[i], L"--capture") == 0 || wcscmp(argv[i], L"-capture") == 0) {
      args.captureMode = true;
    } else if (wcscmp(argv[i], L"--compare") == 0 || wcscmp(argv[i], L"-compare") == 0) {
      args.compareMode = true;
    } else if (wcscmp(argv[i], L"--reference") == 0 || wcscmp(argv[i], L"-reference") == 0) {
      if (i + 1 < argc) args.referenceDir = argv[++i];
    } else if (wcscmp(argv[i], L"--runtime-state") == 0 || wcscmp(argv[i], L"-runtime-state") == 0) {
      args.runtimeStateMode = true;
    } else if (wcscmp(argv[i], L"--retroarch-snapshot") == 0 || wcscmp(argv[i], L"-retroarch-snapshot") == 0) {
      if (i + 1 < argc) args.retroarchSnapshotPath = argv[++i];
    } else if (wcscmp(argv[i], L"--regression-test") == 0 || wcscmp(argv[i], L"-regression-test") == 0) {
      args.regressionTestMode = true;
    } else if (wcscmp(argv[i], L"--visual-reference") == 0 || wcscmp(argv[i], L"-visual-reference") == 0) {
      args.visualReferenceMode = true;
      if (i + 1 < argc && argv[i + 1][0] != L'-') args.visualReferencePath = argv[++i];
    } else if (wcscmp(argv[i], L"--presets-dir") == 0 || wcscmp(argv[i], L"-presets-dir") == 0) {
      if (i + 1 < argc) args.presetsDir = argv[++i];
    } else if (wcscmp(argv[i], L"--frames") == 0 || wcscmp(argv[i], L"-frames") == 0) {
      if (i + 1 < argc) args.frames = _wtoi(argv[++i]);
    }
  }
  return args;
}

} // namespace monix
