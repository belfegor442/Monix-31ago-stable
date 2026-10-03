#include "MonixApp.hpp"
#include "updater/AutoUpdater.hpp"
#include "updater/Version.hpp"

#include <mutex>

using namespace monix;

namespace {
std::mutex s_updateInfoMutex;
monix::updater::UpdateInfo s_pendingUpdateInfo;
bool s_updateInfoReady = false;
std::unique_ptr<monix::updater::AutoUpdater> s_updater;
bool s_updateManualCheck = false;
bool s_autoCheckDone = false;
std::mutex s_installMutex;
std::wstring s_installError;
bool s_installOk = false;
bool s_installReady = false;
}  // namespace
void MonixApp::BeginUpdateCheck(bool showDialog) {
  s_updateManualCheck = showDialog;
  if (!s_updater) {
    s_updater = std::make_unique<monix::updater::AutoUpdater>();
  }
  s_updater->SetServerUrl(GetConfig().updateServer);
  HWND hCopy = hwnd_.load();
  if (!hCopy) return;
  {
    std::lock_guard<std::recursive_mutex> lock(stateMutex_);
    if (state_.updateState.checking) return;
    state_.updateState.checking = true;
    if (showDialog) {
      state_.updateState.dialogVisible = true;
    }
  }
  InvalidateRect(hCopy, nullptr, FALSE);
  s_updater->CheckForUpdateAsync([hCopy](const monix::updater::UpdateInfo& info) {
    {
      std::lock_guard<std::mutex> lock(s_updateInfoMutex);
      s_pendingUpdateInfo = info;
      s_updateInfoReady = true;
    }
    PostMessage(hCopy, WM_USER + 77, 0, 0);
  });
}

void MonixApp::HandleUpdateInfoMessage(HWND hwnd) {
  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  monix::updater::UpdateInfo info;
  {
    std::lock_guard<std::mutex> infoLock(s_updateInfoMutex);
    if (!s_updateInfoReady) return;
    info = s_pendingUpdateInfo;
    s_updateInfoReady = false;
  }
  state_.updateState.checking = false;
  if (state_.updateState.installing) {
    s_updateManualCheck = false;
    return;
  }
  state_.updateState.updateAvailable = info.available;
  state_.updateState.latestVersion = info.latestVersion;
  state_.updateState.currentVersion = info.currentVersion;
  state_.updateState.releaseNotes = info.body;
  state_.updateState.downloadUrl = !info.exeDownloadUrl.empty() ? info.exeDownloadUrl : info.htmlUrl;
  state_.updateState.checkError = info.checked ? std::wstring() : (L"Update check failed: " + info.error);
  if (info.checked) {
    state_.updateState.checkedThisSession = true;
  }
  if (s_updateManualCheck || info.available) {
    state_.updateState.dialogVisible = true;
    if (!s_updateManualCheck && info.available) {
      SetToast(L"Update available: " + info.latestVersion);
    }
  }
  s_updateManualCheck = false;
  InvalidateRect(hwnd, nullptr, FALSE);
}

void MonixApp::BeginUpdateInstall() {
  HWND hCopy = hwnd_.load();
  if (!hCopy) return;
  std::wstring url;
  {
    std::lock_guard<std::recursive_mutex> lock(stateMutex_);
    if (state_.updateState.installing || state_.updateState.downloadUrl.empty()) return;
    state_.updateState.installing = true;
    state_.updateState.installStatus = L"Downloading update...";
    url = state_.updateState.downloadUrl;
  }
  if (!s_updater) {
    s_updater = std::make_unique<monix::updater::AutoUpdater>();
  }
  s_updater->SetServerUrl(GetConfig().updateServer);
  InvalidateRect(hCopy, nullptr, FALSE);
  s_updater->ApplyUpdateAsync(url, [hCopy](bool ok, const std::wstring& error) {
    {
      std::lock_guard<std::mutex> lock(s_installMutex);
      s_installOk = ok;
      s_installError = error;
      s_installReady = true;
    }
    PostMessage(hCopy, WM_MONIX_INSTALL_RESULT, 0, 0);
  });
}

void MonixApp::HandleUpdateInstallResult(HWND hwnd) {
  bool ok = false;
  std::wstring error;
  {
    std::lock_guard<std::mutex> lock(s_installMutex);
    if (!s_installReady) return;
    ok = s_installOk;
    error = s_installError;
    s_installReady = false;
  }
  {
    std::lock_guard<std::recursive_mutex> lock(stateMutex_);
    state_.updateState.installing = false;
    state_.updateState.installStatus.clear();
    state_.updateState.dialogVisible = ok ? false : state_.updateState.updateAvailable;
  }
  InvalidateRect(hwnd, nullptr, FALSE);
  if (ok) {
    DestroyWindow(hwnd);
    return;
  }
  SetToast(L"Update failed: " + error);
}

void MonixApp::MaybeStartAutoUpdate() {
  if (!s_autoCheckDone && state_.loggedIn && !state_.intro.active &&
      !state_.updateState.checking && !state_.updateState.checkedThisSession &&
      !state_.updateState.installing &&
      !testMode_ && !parityCapture_ && !parityCompare_ &&
      !regressionTestMode_ && !runtimeStateEnabled_) {
    s_autoCheckDone = true;
    s_updateManualCheck = false;
    BeginUpdateCheck(false);
  }
}