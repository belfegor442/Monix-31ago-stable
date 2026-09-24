#include "AutoUpdater.hpp"
#include "Version.hpp"
#include "../core/TextUtils.hpp"

#include <algorithm>
#include <sstream>
#include <vector>

#pragma comment(lib, "winhttp.lib")

namespace monix::updater {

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
  if (hSession_) {
    WinHttpCloseHandle(hSession_);
    hSession_ = nullptr;
  }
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

bool AutoUpdater::HttpsGet(const std::wstring& url, std::string& responseBody) {
  if (!hSession_) return false;

  URL_COMPONENTS urlComp{};
  urlComp.dwStructSize = sizeof(urlComp);
  urlComp.dwSchemeLength = 1;
  urlComp.dwHostNameLength = 1;
  urlComp.dwUrlPathLength = 1;
  urlComp.dwExtraInfoLength = 1;
  urlComp.nScheme = INTERNET_SCHEME_HTTPS;

  if (!WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0, &urlComp)) {
    return false;
  }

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

  responseBody.clear();
  DWORD bytesAvailable = 0;
  while (WinHttpQueryDataAvailable(hRequest, &bytesAvailable) && bytesAvailable > 0) {
    std::vector<char> buffer(bytesAvailable + 1, 0);
    DWORD bytesRead = 0;
    if (WinHttpReadData(hRequest, buffer.data(), bytesAvailable, &bytesRead)) {
      responseBody.append(buffer.data(), bytesRead);
    }
    bytesAvailable = 0;
  }

  WinHttpCloseHandle(hRequest);
  WinHttpCloseHandle(hConnect);
  return !responseBody.empty();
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
            // Encode code point as UTF-8 (surrogate pairs not expected in release fields).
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
  auto parse = [](const std::wstring& v) -> std::tuple<int, int, int> {
    std::wstring cleaned = v;
    if (!cleaned.empty() && (cleaned[0] == L'v' || cleaned[0] == L'V')) {
      cleaned = cleaned.substr(1);
    }
    int major = 0, minor = 0, patch = 0;
    std::wistringstream iss(cleaned);
    wchar_t dot;
    iss >> major;
    if (iss.peek() == L'.') { iss >> dot >> minor; }
    if (iss.peek() == L'.') { iss >> dot >> patch; }
    return {major, minor, patch};
  };

  auto [rm, rp, rpa] = parse(remote);
  auto [lm, lp, lpa] = parse(local);

  if (rm != lm) return rm > lm;
  if (rp != lp) return rp > lp;
  return rpa > lpa;
}

void AutoUpdater::CheckForUpdateAsync(Callback callback) {
  if (checking_.load()) return;

  CancelPendingCheck();
  checking_.store(true);

  worker_ = std::thread([this, cb = std::move(callback)]() {
    UpdateInfo info{};
    info.currentVersion = MONIX_VERSION_TAG_W;

    std::string response;
    if (HttpsGet(MONIX_GITHUB_API_URL_W, response)) {
      std::string tagName, body, htmlUrl;

      if (ParseJsonString(response, "tag_name", tagName)) {
        info.tagName = monix::Utf8ToWide(tagName);
        info.latestVersion = info.tagName;
      }

      if (ParseJsonString(response, "body", body)) {
        info.body = monix::Utf8ToWide(body);
      }

      if (ParseJsonString(response, "html_url", htmlUrl)) {
        info.htmlUrl = monix::Utf8ToWide(htmlUrl);
      }

      auto assetsPos = response.find("\"assets\"");
      if (assetsPos != std::string::npos) {
        auto bracketStart = response.find('[', assetsPos);
        if (bracketStart != std::string::npos) {
          auto bracketEnd = response.find(']', bracketStart);
          if (bracketEnd != std::string::npos) {
            std::string assetsSection = response.substr(bracketStart, bracketEnd - bracketStart + 1);
            std::string nameKey = "\"name\"";
            auto namePos = assetsSection.find(nameKey);
            if (namePos != std::string::npos) {
              std::string assetName;
              if (ParseJsonString(assetsSection.substr(namePos), "name", assetName)) {
                if (assetName.find(".exe") != std::string::npos && assetName.find("Hw.exe") == std::string::npos) {
                  std::string browserUrl;
                  if (ParseJsonString(assetsSection.substr(namePos), "browser_download_url", browserUrl)) {
                    info.exeDownloadUrl = monix::Utf8ToWide(browserUrl);
                  }
                }
              }
            }
          }
        }
      }

      if (!info.tagName.empty()) {
        info.available = CompareVersions(info.tagName, info.currentVersion);
      }
    }

    if (info.htmlUrl.empty()) {
      info.htmlUrl = MONIX_GITHUB_RELEASES_URL_W;
    }

    checking_.store(false);
    if (cb) cb(info);
  });
}

bool AutoUpdater::CheckForUpdateSync(UpdateInfo& info) {
  info.currentVersion = MONIX_VERSION_TAG_W;

  std::string response;
  if (!HttpsGet(MONIX_GITHUB_API_URL_W, response)) {
    info.htmlUrl = MONIX_GITHUB_RELEASES_URL_W;
    return false;
  }

  std::string tagName, body, htmlUrl;
  if (ParseJsonString(response, "tag_name", tagName)) {
    info.tagName = monix::Utf8ToWide(tagName);
    info.latestVersion = info.tagName;
  }
  if (ParseJsonString(response, "body", body)) {
    info.body = monix::Utf8ToWide(body);
  }
  if (ParseJsonString(response, "html_url", htmlUrl)) {
    info.htmlUrl = monix::Utf8ToWide(htmlUrl);
  }

  if (info.htmlUrl.empty()) {
    info.htmlUrl = MONIX_GITHUB_RELEASES_URL_W;
  }

  if (!info.tagName.empty()) {
    info.available = CompareVersions(info.tagName, info.currentVersion);
  }

  return info.available;
}

} // namespace monix::updater
