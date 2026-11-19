#include "WindowsPlatform.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <tlhelp32.h>
#include <iphlpapi.h>
#include <wtsapi32.h>
#include <psapi.h>
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "wtsapi32.lib")
#pragma comment(lib, "psapi.lib")

#include <algorithm>
#include <cwchar>
#include <limits>

namespace monix::platform::windows {

namespace {
std::string wideToUtf8(const wchar_t* value) {
  if (!value || !*value) return {};
  const int size = WideCharToMultiByte(CP_UTF8, 0, value, -1, nullptr, 0, nullptr, nullptr);
  if (size <= 1) return {};
  std::string result(static_cast<std::size_t>(size), '\0');
  const int converted =
      WideCharToMultiByte(CP_UTF8, 0, value, -1, result.data(), size, nullptr, nullptr);
  if (converted != size) return {};
  result.resize(static_cast<std::size_t>(size - 1));
  return result;
}

std::wstring utf8ToWide(const std::string& value) {
  if (value.empty() || value.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
    return {};
  }
  const int size = MultiByteToWideChar(
      CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), nullptr, 0);
  if (size <= 0) return {};
  std::wstring result(static_cast<std::size_t>(size), L'\0');
  if (MultiByteToWideChar(
          CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()),
          result.data(), size) != size) {
    return {};
  }
  return result;
}
}

PlatformType WindowsProcessProvider::platform() const { return PlatformType::Windows; }

std::vector<ProcessInfo> WindowsProcessProvider::enumerateProcesses() const {
  std::vector<ProcessInfo> result;
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snap == INVALID_HANDLE_VALUE) return result;

  PROCESSENTRY32W pe;
  pe.dwSize = sizeof(pe);

  if (Process32FirstW(snap, &pe)) {
    do {
      ProcessInfo info;
      info.pid = pe.th32ProcessID;
      info.parent_pid = pe.th32ParentProcessID;
      info.name = wideToUtf8(pe.szExeFile);
      result.push_back(info);
    } while (Process32NextW(snap, &pe));
  }
  CloseHandle(snap);
  return result;
}

ProcessInfo WindowsProcessProvider::getProcessInfo(std::uint64_t pid) const {
  ProcessInfo info;
  HANDLE proc = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, static_cast<DWORD>(pid));
  if (proc) {
    info.pid = pid;
    WCHAR buf[MAX_PATH]{};
    if (GetModuleBaseNameW(proc, NULL, buf, MAX_PATH)) {
      info.name = wideToUtf8(buf);
    }
    CloseHandle(proc);
  }
  return info;
}

bool WindowsProcessProvider::isProcessRunning(std::uint64_t pid) const {
  HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
  if (proc) {
    CloseHandle(proc);
    return true;
  }
  return GetLastError() == ERROR_ACCESS_DENIED;
}

PlatformType WindowsFileSystemProvider::platform() const { return PlatformType::Windows; }

std::vector<FileSystemEntry> WindowsFileSystemProvider::listDirectory(const std::string& path) const {
  std::vector<FileSystemEntry> result;
  std::wstring widePath = utf8ToWide(path);
  if (widePath.empty()) return result;
  WIN32_FIND_DATAW fd{};
  std::wstring pattern = widePath + L"\\*";
  HANDLE find = FindFirstFileW(pattern.c_str(), &fd);
  if (find == INVALID_HANDLE_VALUE) return result;

  do {
    if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
    FileSystemEntry entry;
    entry.name = wideToUtf8(fd.cFileName);
    entry.path = wideToUtf8((widePath + L"\\" + fd.cFileName).c_str());
    entry.is_directory = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    entry.is_file = !entry.is_directory;
    entry.is_hidden = (fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) != 0;
    entry.size_bytes = (static_cast<std::uint64_t>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
    result.push_back(entry);
  } while (FindNextFileW(find, &fd));

  FindClose(find);
  return result;
}

bool WindowsFileSystemProvider::fileExists(const std::string& path) const {
  const std::wstring widePath = utf8ToWide(path);
  return !widePath.empty() && GetFileAttributesW(widePath.c_str()) != INVALID_FILE_ATTRIBUTES;
}

std::uint64_t WindowsFileSystemProvider::fileSize(const std::string& path) const {
  const std::wstring widePath = utf8ToWide(path);
  if (widePath.empty()) return 0;
  WIN32_FILE_ATTRIBUTE_DATA data;
  if (GetFileAttributesExW(widePath.c_str(), GetFileExInfoStandard, &data)) {
    return (static_cast<std::uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
  }
  return 0;
}

bool WindowsFileSystemProvider::isReadable(const std::string& path) const {
  const std::wstring widePath = utf8ToWide(path);
  if (widePath.empty()) return false;
  HANDLE h = CreateFileW(widePath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,
    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  if (h != INVALID_HANDLE_VALUE) {
    CloseHandle(h);
    return true;
  }
  return false;
}

PlatformType WindowsNetworkProvider::platform() const { return PlatformType::Windows; }

std::vector<NetworkInterface> WindowsNetworkProvider::enumerateInterfaces() const {
  std::vector<NetworkInterface> result;
  ULONG bufLen = 15000;
  std::vector<BYTE> buffer(bufLen);
  ULONG ret = ERROR_BUFFER_OVERFLOW;
  for (int attempt = 0; attempt < 3 && ret == ERROR_BUFFER_OVERFLOW; ++attempt) {
    auto* adapters = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buffer.data());
    ret = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_PREFIX, NULL, adapters, &bufLen);
    if (ret == ERROR_BUFFER_OVERFLOW && bufLen > buffer.size()) {
      buffer.resize(bufLen);
    }
  }
  if (ret == NO_ERROR) {
    auto* adapters = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buffer.data());
    for (PIP_ADAPTER_ADDRESSES aa = adapters; aa != NULL; aa = aa->Next) {
      NetworkInterface iface;
      iface.name = aa->AdapterName;
      iface.is_up = (aa->OperStatus == IfOperStatusUp);
      if (aa->FirstUnicastAddress && aa->FirstUnicastAddress->Address.lpSockaddr) {
        const auto* address = aa->FirstUnicastAddress->Address.lpSockaddr;
        char ip[INET6_ADDRSTRLEN]{};
        if (address->sa_family == AF_INET) {
          const auto* sa = reinterpret_cast<const sockaddr_in*>(address);
          if (inet_ntop(AF_INET, &sa->sin_addr, ip, sizeof(ip))) iface.ip_address = ip;
        } else if (address->sa_family == AF_INET6) {
          const auto* sa = reinterpret_cast<const sockaddr_in6*>(address);
          if (inet_ntop(AF_INET6, &sa->sin6_addr, ip, sizeof(ip))) iface.ip_address = ip;
        }
      }
      result.push_back(iface);
    }
  }
  return result;
}

PlatformType WindowsUserSessionProvider::platform() const { return PlatformType::Windows; }

std::vector<UserSession> WindowsUserSessionProvider::enumerateSessions() const {
  std::vector<UserSession> result;
  PWTS_SESSION_INFOA sessions = nullptr;
  DWORD count = 0;
  if (WTSEnumerateSessionsA(WTS_CURRENT_SERVER_HANDLE, 0, 1, &sessions, &count)) {
    for (DWORD i = 0; i < count; i++) {
      UserSession s;
      s.session_id = std::to_string(sessions[i].SessionId);
      s.is_active = (sessions[i].State == WTSActive);
      result.push_back(s);
    }
    WTSFreeMemory(sessions);
  }
  return result;
}

}  // namespace monix::platform::windows
