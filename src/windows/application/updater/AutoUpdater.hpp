#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winhttp.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "shell32.lib")

namespace monix::updater {

struct UpdateInfo {
  bool available = false;
  bool checked = false;
  std::wstring error;
  std::wstring latestVersion;
  std::wstring currentVersion;
  std::wstring tagName;
  std::wstring body;
  std::wstring htmlUrl;
  std::wstring exeDownloadUrl;
};

class AutoUpdater {
public:
  using Callback = std::function<void(const UpdateInfo&)>;
  using ApplyCallback = std::function<void(bool, const std::wstring&)>;

  AutoUpdater();
  ~AutoUpdater();

  void SetServerUrl(const std::wstring& baseUrl);

  void CheckForUpdateAsync(Callback callback);
  bool CheckForUpdateSync(UpdateInfo& info);
  void ApplyUpdateAsync(const std::wstring& downloadUrl, ApplyCallback callback);

  bool IsChecking() const { return checking_.load(); }
  bool IsApplying() const { return applying_.load(); }
  void CancelPendingCheck();

private:
  bool HttpsGet(
      const std::wstring& url,
      std::string& responseBody,
      std::size_t maxResponseBytes);
  bool ParseJsonString(const std::string& json, const std::string& key, std::string& value);
  bool ParseVersion(const std::wstring& version, std::array<uint64_t, 3>& parts) const;
  bool CompareVersions(const std::wstring& remote, const std::wstring& local);
  bool RunPowerShell(const std::wstring& scriptPath, std::wstring& error);
  bool PerformApply(const std::wstring& downloadUrl, std::wstring& error);

  std::atomic<bool> checking_{false};
  std::atomic<bool> applying_{false};
  std::thread worker_;
  std::thread applyWorker_;
  HINTERNET hSession_ = nullptr;
  std::wstring serverUrl_;
};

} // namespace monix::updater
