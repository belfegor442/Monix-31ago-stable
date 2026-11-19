#include "AutoUpdater.hpp"
#include "Version.hpp"
#include "../core/TextUtils.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <filesystem>
#include <fstream>
#include <shellapi.h>
#include <sstream>
#include <vector>

#pragma comment(lib, "winhttp.lib")

namespace monix::updater {

namespace {

constexpr std::size_t kMaxVersionResponseBytes = 1024 * 1024;
constexpr std::size_t kMaxPackageBytes = 256 * 1024 * 1024;

std::wstring NormalizeServerUrl(std::wstring url) {
  while (!url.empty() && (url.back() == L'/' || url.back() == L'\\')) {
    url.pop_back();
  }
  return url;
}

std::wstring ResolveDownloadUrl(const std::wstring& serverUrl, const std::wstring& downloadPath) {
  if (downloadPath.size() >= 8 &&
      _wcsnicmp(downloadPath.c_str(), L"https://", 8) == 0) {
    return downloadPath;
  }
  if (downloadPath.empty()) return {};
  if (downloadPath.find(L"://") != std::wstring::npos) return {};
  if (downloadPath.front() == L'/') return serverUrl + downloadPath;
  return serverUrl + L"/" + downloadPath;
}

} // namespace

AutoUpdater::AutoUpdater() {
  hSession_ = WinHttpOpen(
    L"Monix AutoUpdater/1.0",
    WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
    WINHTTP_NO_PROXY_NAME,
    WINHTTP_NO_PROXY_BYPASS,
    0
  );
  if (hSession_) {
    WinHttpSetTimeouts(hSession_, 5000, 5000, 10000, 10000);
  }
}

AutoUpdater::~AutoUpdater() {
  CancelPendingCheck();
  if (applyWorker_.joinable()) {
    applyWorker_.join();
  }
  if (hSession_) {
    WinHttpCloseHandle(hSession_);
    hSession_ = nullptr;
  }
}

void AutoUpdater::SetServerUrl(const std::wstring& baseUrl) {
  serverUrl_ = NormalizeServerUrl(baseUrl);
}

void AutoUpdater::CancelPendingCheck() {
  checking_.store(false);
  if (!worker_.joinable()) return;
  if (worker_.get_id() == std::this_thread::get_id()) {
    worker_.detach();
  } else {
    worker_.join();
  }
}

bool AutoUpdater::HttpsGet(
    const std::wstring& url,
    std::string& responseBody,
    std::size_t maxResponseBytes) {
  if (!hSession_ || url.empty() ||
      url.size() > std::numeric_limits<DWORD>::max()) {
    return false;
  }

  URL_COMPONENTS urlComp{};
  urlComp.dwStructSize = sizeof(urlComp);
  urlComp.dwSchemeLength = 1;
  urlComp.dwHostNameLength = 1;
  urlComp.dwUrlPathLength = 1;
  urlComp.dwExtraInfoLength = 1;

  if (!WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0, &urlComp)) {
    return false;
  }
  if (urlComp.nScheme != INTERNET_SCHEME_HTTPS) return false;

  std::wstring host(urlComp.lpszHostName, urlComp.dwHostNameLength);
  std::wstring path(urlComp.lpszUrlPath, urlComp.dwUrlPathLength);
  if (urlComp.lpszExtraInfo && urlComp.dwExtraInfoLength > 0) {
    path += std::wstring(urlComp.lpszExtraInfo, urlComp.dwExtraInfoLength);
  }

  HINTERNET hConnect = WinHttpConnect(hSession_, host.c_str(), urlComp.nPort, 0);
  if (!hConnect) return false;

  HINTERNET hRequest = WinHttpOpenRequest(
    hConnect,
    L"GET",
    path.c_str(),
    nullptr,
    WINHTTP_NO_REFERER,
    WINHTTP_DEFAULT_ACCEPT_TYPES,
    WINHTTP_FLAG_SECURE
  );
  if (!hRequest) {
    WinHttpCloseHandle(hConnect);
    return false;
  }
  DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
  if (!WinHttpSetOption(
        hRequest,
        WINHTTP_OPTION_REDIRECT_POLICY,
        &redirectPolicy,
        sizeof(redirectPolicy))) {
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    return false;
  }

  BOOL sent = WinHttpSendRequest(
    hRequest,
    WINHTTP_NO_ADDITIONAL_HEADERS, 0,
    WINHTTP_NO_REQUEST_DATA, 0,
    0, 0
  );

  if (!sent) {
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    return false;
  }

  if (!WinHttpReceiveResponse(hRequest, nullptr)) {
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    return false;
  }

  DWORD statusCode = 0;
  DWORD statusSize = sizeof(statusCode);
  if (!WinHttpQueryHeaders(
        hRequest,
        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX,
        &statusCode,
        &statusSize,
        WINHTTP_NO_HEADER_INDEX) ||
      statusCode != 200) {
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    return false;
  }

  responseBody.clear();
  bool ok = true;
  for (;;) {
    DWORD bytesAvailable = 0;
    if (!WinHttpQueryDataAvailable(hRequest, &bytesAvailable)) {
      ok = false;
      break;
    }
    if (bytesAvailable == 0) break;
    if (responseBody.size() > maxResponseBytes ||
        bytesAvailable > maxResponseBytes - responseBody.size()) {
      ok = false;
      break;
    }
    std::vector<char> buffer(bytesAvailable);
    DWORD bytesRead = 0;
    if (WinHttpReadData(hRequest, buffer.data(), bytesAvailable, &bytesRead) &&
        bytesRead <= bytesAvailable) {
      responseBody.append(buffer.data(), bytesRead);
    } else {
      ok = false;
      break;
    }
  }

  WinHttpCloseHandle(hRequest);
  WinHttpCloseHandle(hConnect);
  return ok && !responseBody.empty();
}

bool AutoUpdater::ParseJsonString(const std::string& json, const std::string& key, std::string& value) {
  std::string searchKey = "\"" + key + "\"";
  auto pos = json.find(searchKey);
  if (pos == std::string::npos) return false;

  auto colonPos = json.find(':', pos + searchKey.size());
  if (colonPos == std::string::npos) return false;

  auto valueStart = json.find_first_not_of(" \t\n\r", colonPos + 1);
  if (valueStart == std::string::npos) return false;

  if (json[valueStart] == '"') {
    std::string out;
    std::size_t i = valueStart + 1;
    bool closed = false;
    while (i < json.size()) {
      char c = json[i];
      if (c == '"') {
        closed = true;
        break;
      }
      if (c == '\\' && i + 1 < json.size()) {
        char esc = json[i + 1];
        switch (esc) {
          case '"': out += '"'; break;
          case '\\': out += '\\'; break;
          case '/': out += '/'; break;
          case 'n': out += '\n'; break;
          case 't': out += '\t'; break;
          case 'r': out += '\r'; break;
          case 'b': out += '\b'; break;
          case 'f': out += '\f'; break;
          case 'u': {
            if (i + 6 > json.size()) return false;
            unsigned code = 0;
            for (int h = 0; h < 4; ++h) {
              char hex = json[i + 2 + h];
              code <<= 4;
              if (hex >= '0' && hex <= '9') code |= static_cast<unsigned>(hex - '0');
              else if (hex >= 'a' && hex <= 'f') code |= static_cast<unsigned>(hex - 'a' + 10);
              else if (hex >= 'A' && hex <= 'F') code |= static_cast<unsigned>(hex - 'A' + 10);
              else return false;
            }
            if (code < 0x80) {
              out += static_cast<char>(code);
            } else if (code < 0x800) {
              out += static_cast<char>(0xC0 | (code >> 6));
              out += static_cast<char>(0x80 | (code & 0x3F));
            } else {
              out += static_cast<char>(0xE0 | (code >> 12));
              out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
              out += static_cast<char>(0x80 | (code & 0x3F));
            }
            i += 6;
            continue;
          }
          default: return false;
        }
        i += 2;
        continue;
      }
      out += c;
      ++i;
    }
    if (!closed) return false;
    value = std::move(out);
  } else {
    auto valueEnd = json.find_first_of(",}\n", valueStart);
    if (valueEnd == std::string::npos) valueEnd = json.size();
    value = json.substr(valueStart, valueEnd - valueStart);
  }
  return true;
}

bool AutoUpdater::CompareVersions(const std::wstring& remote, const std::wstring& local) {
  std::array<uint64_t, 3> remoteParts{};
  std::array<uint64_t, 3> localParts{};
  if (!ParseVersion(remote, remoteParts) || !ParseVersion(local, localParts)) return false;
  return remoteParts > localParts;
}

bool AutoUpdater::ParseVersion(
    const std::wstring& version,
    std::array<uint64_t, 3>& parts) const {
  std::size_t position = 0;
  if (!version.empty() && (version.front() == L'v' || version.front() == L'V')) {
    position = 1;
  }
  for (std::size_t component = 0; component < parts.size(); ++component) {
    if (position >= version.size() || version[position] < L'0' || version[position] > L'9') {
      return false;
    }
    uint64_t value = 0;
    do {
      const uint64_t digit = static_cast<uint64_t>(version[position] - L'0');
      if (value > (std::numeric_limits<uint64_t>::max() - digit) / 10) return false;
      value = value * 10 + digit;
      ++position;
    } while (position < version.size() && version[position] >= L'0' && version[position] <= L'9');
    parts[component] = value;
    if (component + 1 < parts.size()) {
      if (position >= version.size() || version[position] != L'.') return false;
      ++position;
    }
  }
  return position == version.size();
}

void AutoUpdater::CheckForUpdateAsync(Callback callback) {
  if (checking_.load()) return;

  CancelPendingCheck();
  checking_.store(true);

  worker_ = std::thread([this, cb = std::move(callback)]() {
    UpdateInfo info{};
    info.currentVersion = MONIX_VERSION_TAG_W;

    const std::wstring versionUrl =
        serverUrl_.empty() ? std::wstring()
                           : serverUrl_ + L"/api/v1/update/version?package=monix";

    std::string response;
    if (versionUrl.empty()) {
      info.error = L"update service not configured";
    } else if (!HttpsGet(versionUrl, response, kMaxVersionResponseBytes)) {
      info.error = L"request failed";
    } else {
      std::string version, notes, downloadPath;
      std::array<uint64_t, 3> versionParts{};
      const bool parsedVersion =
          ParseJsonString(response, "version", version) && !version.empty() &&
          ParseVersion(monix::Utf8ToWide(version), versionParts);
      if (parsedVersion) {
        info.tagName = monix::Utf8ToWide(version);
        info.latestVersion = info.tagName;
      } else {
        info.error = L"invalid response";
      }

      if (ParseJsonString(response, "release_notes", notes)) {
        info.body = monix::Utf8ToWide(notes);
      }

      if (ParseJsonString(response, "download_url", downloadPath) && !downloadPath.empty()) {
        info.exeDownloadUrl = ResolveDownloadUrl(serverUrl_, monix::Utf8ToWide(downloadPath));
      }

      info.checked = parsedVersion && !info.exeDownloadUrl.empty();
      if (parsedVersion && info.exeDownloadUrl.empty()) {
        info.error = L"missing download URL";
      }
      if (!info.tagName.empty()) {
        info.available = info.checked && CompareVersions(info.tagName, info.currentVersion);
      }
    }

    info.htmlUrl = versionUrl;

    checking_.store(false);
    if (cb) cb(info);
  });
}

bool AutoUpdater::CheckForUpdateSync(UpdateInfo& info) {
  info = UpdateInfo{};
  info.currentVersion = MONIX_VERSION_TAG_W;

  const std::wstring versionUrl =
      serverUrl_.empty() ? std::wstring()
                         : serverUrl_ + L"/api/v1/update/version?package=monix";
  info.htmlUrl = versionUrl;

  std::string response;
  if (versionUrl.empty()) {
    info.error = L"update service not configured";
    return false;
  }
  if (!HttpsGet(versionUrl, response, kMaxVersionResponseBytes)) {
    info.error = L"request failed";
    return false;
  }

  std::string version, notes, downloadPath;
  std::array<uint64_t, 3> versionParts{};
  const bool parsedVersion =
      ParseJsonString(response, "version", version) && !version.empty() &&
      ParseVersion(monix::Utf8ToWide(version), versionParts);
  if (parsedVersion) {
    info.tagName = monix::Utf8ToWide(version);
    info.latestVersion = info.tagName;
  } else {
    info.error = L"invalid response";
  }
  if (ParseJsonString(response, "release_notes", notes)) {
    info.body = monix::Utf8ToWide(notes);
  }
  if (ParseJsonString(response, "download_url", downloadPath) && !downloadPath.empty()) {
    info.exeDownloadUrl = ResolveDownloadUrl(serverUrl_, monix::Utf8ToWide(downloadPath));
  }

  info.checked = parsedVersion && !info.exeDownloadUrl.empty();
  if (parsedVersion && info.exeDownloadUrl.empty()) {
    info.error = L"missing download URL";
  }
  if (!info.tagName.empty()) {
    info.available = info.checked && CompareVersions(info.tagName, info.currentVersion);
  }

  return info.available;
}

void AutoUpdater::ApplyUpdateAsync(const std::wstring& downloadUrl, ApplyCallback callback) {
  if (applying_.load()) return;
  if (applyWorker_.joinable()) {
    applyWorker_.join();
  }
  applying_.store(true);
  applyWorker_ = std::thread([this, downloadUrl, cb = std::move(callback)]() {
    std::wstring error;
    const bool ok = PerformApply(downloadUrl, error);
    applying_.store(false);
    if (cb) cb(ok, error);
  });
}

bool AutoUpdater::RunPowerShell(const std::wstring& scriptPath, std::wstring& error) {
  const std::wstring command =
      L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \"" +
      scriptPath + L"\"";
  std::vector<wchar_t> mutableCommand(command.begin(), command.end());
  mutableCommand.push_back(L'\0');

  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(
        nullptr,
        mutableCommand.data(),
        nullptr,
        nullptr,
        FALSE,
        CREATE_NO_WINDOW,
        nullptr,
        nullptr,
        &si,
        &pi)) {
    error = L"cannot start extraction";
    return false;
  }

  CloseHandle(pi.hThread);
  const DWORD waitResult = WaitForSingleObject(pi.hProcess, 120000);
  DWORD exitCode = 1;
  GetExitCodeProcess(pi.hProcess, &exitCode);
  if (waitResult != WAIT_OBJECT_0) {
    TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hProcess);
    error = L"package extraction timed out";
    return false;
  }
  CloseHandle(pi.hProcess);
  if (exitCode != 0) {
    error = L"package extraction failed";
    return false;
  }
  return true;
}

bool AutoUpdater::PerformApply(const std::wstring& downloadUrl, std::wstring& error) {
  wchar_t tempPath[MAX_PATH] {};
  if (GetTempPathW(MAX_PATH, tempPath) == 0) {
    error = L"cannot resolve temp directory";
    return false;
  }
  const std::filesystem::path workDir = std::filesystem::path(tempPath) / L"monix-update";

  std::error_code ec;
  std::filesystem::remove_all(workDir, ec);
  ec.clear();
  std::filesystem::create_directories(workDir, ec);
  if (!std::filesystem::is_directory(workDir)) {
    error = L"cannot create working directory";
    return false;
  }

  std::string packageBytes;
  if (downloadUrl.empty() || !HttpsGet(downloadUrl, packageBytes, kMaxPackageBytes)) {
    error = L"download failed";
    return false;
  }
  if (packageBytes.size() < 4 || packageBytes[0] != 'P' || packageBytes[1] != 'K') {
    error = L"invalid update package";
    return false;
  }

  const auto zipPath = workDir / L"update.zip";
  const auto extractDir = workDir / L"extracted";
  {
    std::ofstream out(zipPath, std::ios::binary);
    if (!out) {
      error = L"cannot write update package";
      return false;
    }
    out.write(packageBytes.data(), static_cast<std::streamsize>(packageBytes.size()));
    if (!out.good()) {
      error = L"cannot write update package";
      return false;
    }
  }

  auto psQuote = [](const std::filesystem::path& p) {
    std::wstring s = p.wstring();
    std::wstring quoted;
    quoted.reserve(s.size() + 2);
    quoted.push_back(L'\'');
    for (const wchar_t ch : s) {
      if (ch == L'\'') {
        quoted += L"''";
      } else {
        quoted.push_back(ch);
      }
    }
    quoted.push_back(L'\'');
    return quoted;
  };

  const auto scriptPath = workDir / L"expand.ps1";
  {
    const std::wstring script =
        L"Expand-Archive -LiteralPath " + psQuote(zipPath) +
        L" -DestinationPath " + psQuote(extractDir) + L" -Force\r\n";
    const std::string scriptUtf8 = monix::WideToUtf8(script);
    std::ofstream out(scriptPath, std::ios::binary);
    if (!out) {
      error = L"cannot write extraction script";
      return false;
    }
    out.write("\xEF\xBB\xBF", 3);
    out.write(scriptUtf8.data(), static_cast<std::streamsize>(scriptUtf8.size()));
    if (!out.good()) {
      error = L"cannot write extraction script";
      return false;
    }
  }

  if (!RunPowerShell(scriptPath, error)) {
    return false;
  }

  std::filesystem::path newExe;
  ec.clear();
  if (std::filesystem::exists(extractDir, ec)) {
    std::filesystem::recursive_directory_iterator it(extractDir, ec), end;
    while (!ec && it != end) {
      if (it->is_regular_file(ec) &&
          _wcsicmp(it->path().filename().c_str(), L"Monix.exe") == 0) {
        newExe = it->path();
        break;
      }
      it.increment(ec);
    }
  }
  if (newExe.empty()) {
    error = L"Monix.exe not found in update package";
    return false;
  }

  wchar_t modulePath[MAX_PATH] {};
  if (GetModuleFileNameW(nullptr, modulePath, MAX_PATH) == 0) {
    error = L"cannot resolve current executable";
    return false;
  }
  const std::filesystem::path exePath = modulePath;
  const std::filesystem::path batPath = workDir / L"update.bat";

  {
    const unsigned long pid = GetCurrentProcessId();
    auto toAcp = [](const std::wstring& s) -> std::string {
      if (s.empty()) return {};
      const int size = WideCharToMultiByte(
        CP_ACP, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
      if (size <= 0) return {};
      std::string out(static_cast<size_t>(size), '\0');
      WideCharToMultiByte(
        CP_ACP, 0, s.c_str(), static_cast<int>(s.size()), out.data(), size, nullptr, nullptr);
      return out;
    };
    const std::string exe = toAcp(exePath.wstring());
    const std::string fresh = toAcp(newExe.wstring());
    const std::string work = toAcp(workDir.wstring());
    const std::string pidText = std::to_string(pid);

    std::ofstream bat(batPath);
    if (!bat) {
      error = L"cannot write update script";
      return false;
    }
    bat << "@echo off\r\n";
    bat << "setlocal\r\n";
    bat << ":wait\r\n";
    bat << "timeout /t 1 /nobreak >nul\r\n";
    bat << "tasklist /FI \"PID eq " << pidText << "\" 2>nul | find /I \"" << pidText << "\" >nul\r\n";
    bat << "if not errorlevel 1 goto wait\r\n";
    bat << "copy /Y \"" << fresh << "\" \"" << exe << "\" >nul 2>&1\r\n";
    bat << "if not errorlevel 1 goto installed\r\n";
    bat << "if /I \"%~1\"==\"elevated\" goto failed\r\n";
    bat << "powershell -NoProfile -Command \"Start-Process -FilePath '%~f0' -Verb RunAs -ArgumentList elevated -Wait\" >nul 2>&1\r\n";
    bat << "if exist \"" << exe << "\" (rmdir /S /Q \"" << work << "\" >nul 2>&1 & del \"%~f0\" >nul 2>&1 & exit /b 0)\r\n";
    bat << ":failed\r\n";
    bat << "if exist \"" << exe << ".bak\" (\r\n";
    bat << "  copy /Y \"" << exe << ".bak\" \"" << exe << "\" >nul 2>&1\r\n";
    bat << "  start \"\" \"" << exe << "\"\r\n";
    bat << ")\r\n";
    bat << "rmdir /S /Q \"" << work << "\" >nul 2>&1\r\n";
    bat << "del \"%~f0\" >nul 2>&1\r\n";
    bat << "exit /b 1\r\n";
    bat << ":installed\r\n";
    bat << "if exist \"" << exe << ".bak\" del \"" << exe << ".bak\" >nul 2>&1\r\n";
    bat << "start \"\" \"" << exe << "\"\r\n";
    bat << "rmdir /S /Q \"" << work << "\" >nul 2>&1\r\n";
    bat << "del \"%~f0\" >nul 2>&1\r\n";
    bat << "exit /b 0\r\n";
    if (!bat.good()) {
      error = L"cannot write update script";
      return false;
    }
  }

  ec.clear();
  const std::filesystem::path bakPath = exePath.wstring() + L".bak";
  std::filesystem::rename(exePath, bakPath, ec);
  if (ec) {
    error = L"cannot replace running executable: " + monix::Utf8ToWide(ec.message());
    return false;
  }

  HINSTANCE launched = ShellExecuteW(nullptr, L"open", batPath.c_str(), nullptr, nullptr, SW_HIDE);
  if (reinterpret_cast<INT_PTR>(launched) <= 32) {
    std::error_code restoreEc;
    std::filesystem::rename(bakPath, exePath, restoreEc);
    error = L"cannot start update script";
    return false;
  }
  return true;
}

} // namespace monix::updater
