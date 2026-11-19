#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <shlobj.h>

#include <cstdint>
#include <string>

#include "RegistryCollector.hpp"

namespace monix {

unsigned long HashRegistryValues(HKEY hKey) {
  unsigned long hash = 2166136261u;
  wchar_t valueName[128];
  BYTE data[256];
  DWORD valueNameLen, dataLen, valueType;
  DWORD index = 0;
  const DWORD kMaxValues = 128;
  while (index < kMaxValues) {
    valueNameLen = 128;
    dataLen = 256;
    LONG rc = RegEnumValueW(hKey, index, valueName, &valueNameLen, nullptr, &valueType, data, &dataLen);
    if (rc == ERROR_MORE_DATA) {
      ++index;
      continue;
    }
    if (rc != ERROR_SUCCESS) break;
    for (DWORD i = 0; i < valueNameLen; ++i) {
      hash ^= static_cast<unsigned char>(valueName[i]);
      hash *= 16777619u;
    }
    if (dataLen > 0 && dataLen <= 256) {
      for (DWORD i = 0; i < dataLen; ++i) {
        hash ^= data[i];
        hash *= 16777619u;
      }
    }
    ++index;
  }
  return hash;
}

void CollectRegistryData(Snapshot& snapshot) {
  // A poll starts from the prior Snapshot. Clear every registry-owned output
  // before querying so inaccessible keys cannot retain old values.
  snapshot.regKeyCountRun = snapshot.regValueCountRun = 0; snapshot.regHashRun = 0;
  snapshot.regKeyCountRunOnce = snapshot.regValueCountRunOnce = 0; snapshot.regHashRunOnce = 0;
  snapshot.regKeyCountShell = snapshot.regValueCountShell = 0; snapshot.regHashShell = 0;
  snapshot.regKeyCountPolicies = snapshot.regValueCountPolicies = 0; snapshot.regHashPolicies = 0;
  snapshot.regKeyCountServices = snapshot.regValueCountServices = 0; snapshot.regHashServices = 0;
  snapshot.regKeyCountDrivers = snapshot.regValueCountDrivers = 0; snapshot.regHashDrivers = 0;
  snapshot.regKeyCountFirewall = snapshot.regValueCountFirewall = 0; snapshot.regHashFirewall = 0;
  snapshot.regKeyCountUac = snapshot.regValueCountUac = 0; snapshot.regHashUac = 0;
  snapshot.regKeyCountTaskSched = snapshot.regValueCountTaskSched = 0; snapshot.regHashTaskSched = 0;
  snapshot.regKeyCountCom = snapshot.regValueCountCom = 0; snapshot.regHashCom = 0;
  snapshot.regKeyCountTelemetry = snapshot.regValueCountTelemetry = 0; snapshot.regHashTelemetry = 0;
  snapshot.regKeyCountAudit = snapshot.regValueCountAudit = 0; snapshot.regHashAudit = 0;
  snapshot.regKeyCountEnv = snapshot.regValueCountEnv = 0; snapshot.regHashEnv = 0;
  snapshot.regKeyCountPath = snapshot.regValueCountPath = 0; snapshot.regHashPath = 0;
  snapshot.regKeyCountAppAssoc = snapshot.regValueCountAppAssoc = 0; snapshot.regHashAppAssoc = 0;
  snapshot.regKeyCountShellExt = snapshot.regValueCountShellExt = 0; snapshot.regHashShellExt = 0;
  snapshot.regKeyCountDefApp = snapshot.regValueCountDefApp = 0; snapshot.regHashDefApp = 0;
  snapshot.regKeyCountFileAssoc = snapshot.regValueCountFileAssoc = 0; snapshot.regHashFileAssoc = 0;
  snapshot.regKeyCountConfigFile = snapshot.regValueCountConfigFile = 0; snapshot.regHashConfigFile = 0;
  snapshot.regHashEnvPath = 0;
  snapshot.regHiveValidBits = 0;
  snapshot.startupFolderCount = 0;
  snapshot.envVarCount = 0;
  struct RegMonKey {
    const wchar_t* subKey;
    int* outKeyCount;
    int* outValueCount;
    unsigned long* outHash;
    unsigned validBit;
  };

  const RegMonKey keys[] = {
    { L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", &snapshot.regKeyCountRun, &snapshot.regValueCountRun, &snapshot.regHashRun, kRegHiveRun },
    { L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\RunOnce", &snapshot.regKeyCountRunOnce, &snapshot.regValueCountRunOnce, &snapshot.regHashRunOnce, kRegHiveRunOnce },
    { L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\Explorer\\Run", &snapshot.regKeyCountShell, &snapshot.regValueCountShell, &snapshot.regHashShell, kRegHiveShell },
    { L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies", &snapshot.regKeyCountPolicies, &snapshot.regValueCountPolicies, &snapshot.regHashPolicies, kRegHivePolicies },
    { L"SYSTEM\\CurrentControlSet\\Services", &snapshot.regKeyCountServices, &snapshot.regValueCountServices, &snapshot.regHashServices, kRegHiveServices },
    { L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}", &snapshot.regKeyCountDrivers, &snapshot.regValueCountDrivers, &snapshot.regHashDrivers, kRegHiveDrivers },
    { L"SYSTEM\\CurrentControlSet\\Services\\SharedAccess\\Parameters\\FirewallPolicy", &snapshot.regKeyCountFirewall, &snapshot.regValueCountFirewall, &snapshot.regHashFirewall, kRegHiveFirewall },
    { L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System", &snapshot.regKeyCountUac, &snapshot.regValueCountUac, &snapshot.regHashUac, kRegHiveUac },
    { L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Schedule\\TaskCache", &snapshot.regKeyCountTaskSched, &snapshot.regValueCountTaskSched, &snapshot.regHashTaskSched, kRegHiveTaskSched },
    { L"SOFTWARE\\Classes\\CLSID", &snapshot.regKeyCountCom, &snapshot.regValueCountCom, &snapshot.regHashCom, kRegHiveCom },
    { L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Diagnostics\\DiagTrack", &snapshot.regKeyCountTelemetry, &snapshot.regValueCountTelemetry, &snapshot.regHashTelemetry, kRegHiveTelemetry },
    { L"SYSTEM\\CurrentControlSet\\Control\\Lsa", &snapshot.regKeyCountAudit, &snapshot.regValueCountAudit, &snapshot.regHashAudit, kRegHiveAudit },
    { L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment", &snapshot.regKeyCountPath, &snapshot.regValueCountPath, &snapshot.regHashPath, kRegHivePath },
    { L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts", &snapshot.regKeyCountAppAssoc, &snapshot.regValueCountAppAssoc, &snapshot.regHashAppAssoc, kRegHiveAppAssoc },
    { L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Shell Extensions\\Approved", &snapshot.regKeyCountShellExt, &snapshot.regValueCountShellExt, &snapshot.regHashShellExt, kRegHiveShellExt },
    { L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Desktop\\NameSpace", &snapshot.regKeyCountDefApp, &snapshot.regValueCountDefApp, &snapshot.regHashDefApp, kRegHiveDefApp },
    { L"SOFTWARE\\Classes", &snapshot.regKeyCountFileAssoc, &snapshot.regValueCountFileAssoc, &snapshot.regHashFileAssoc, kRegHiveFileAssoc },
  };

  for (const auto& mon : keys) {
    HKEY hKey;
    LONG rc = RegOpenKeyExW(HKEY_LOCAL_MACHINE, mon.subKey, 0, KEY_READ, &hKey);
    if (rc == ERROR_SUCCESS) {
      DWORD subKeyCount = 0, valueCount = 0, maxSubKeyLen = 0, maxValueNameLen = 0, maxDataLen = 0;
      if (RegQueryInfoKeyW(hKey, nullptr, nullptr, nullptr, &subKeyCount, &maxSubKeyLen, nullptr, &valueCount, &maxValueNameLen, &maxDataLen, nullptr, nullptr) == ERROR_SUCCESS) {
        *mon.outKeyCount = static_cast<int>(subKeyCount);
        *mon.outValueCount = static_cast<int>(valueCount);
        if (valueCount <= 256) {
          *mon.outHash = HashRegistryValues(hKey);
        } else {
          *mon.outHash = valueCount * 2654435761u;
        }
        snapshot.regHiveValidBits |= mon.validBit;
      }
      RegCloseKey(hKey);
    } else if (rc == ERROR_FILE_NOT_FOUND) {
      snapshot.regHiveValidBits |= mon.validBit;
    }
  }

  HKEY hEnv;
  LONG envRc = RegOpenKeyExW(HKEY_CURRENT_USER, L"Environment", 0, KEY_READ, &hEnv);
  if (envRc == ERROR_SUCCESS) {
    DWORD subKeyCount = 0, valueCount = 0;
    if (RegQueryInfoKeyW(hEnv, nullptr, nullptr, nullptr, &subKeyCount, nullptr, nullptr, &valueCount, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS) {
      snapshot.regKeyCountEnv = static_cast<int>(subKeyCount);
      snapshot.regValueCountEnv = static_cast<int>(valueCount);
      snapshot.regHashEnv = HashRegistryValues(hEnv);
      snapshot.regHiveValidBits |= kRegHiveEnv;
    }
    RegCloseKey(hEnv);
  } else if (envRc == ERROR_FILE_NOT_FOUND) {
    snapshot.regHiveValidBits |= kRegHiveEnv;
  }

  wchar_t pathBuf[32768];
  DWORD pathLen = 32768;
  if (RegGetValueW(HKEY_LOCAL_MACHINE,
    L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment",
    L"Path", RRF_RT_REG_SZ, nullptr, pathBuf, &pathLen) == ERROR_SUCCESS) {
    unsigned long h = 2166136261u;
    for (DWORD i = 0; i < pathLen / sizeof(wchar_t); ++i) {
      h ^= static_cast<unsigned char>(pathBuf[i]);
      h *= 16777619u;
    }
    snapshot.regHashEnvPath = h;
  }

  wchar_t configModulePath[MAX_PATH] {};
  DWORD configModuleLen = GetModuleFileNameW(nullptr, configModulePath, MAX_PATH);
  if (configModuleLen > 0 && configModuleLen < MAX_PATH) {
    std::wstring configPath(configModulePath, configModuleLen);
    const auto slashPos = configPath.find_last_of(L"\\/");
    if (slashPos != std::wstring::npos) {
      configPath.resize(slashPos + 1);
    }
    configPath += L"monix.ini";
    WIN32_FILE_ATTRIBUTE_DATA configAttr {};
    if (GetFileAttributesExW(configPath.c_str(), GetFileExInfoStandard, &configAttr)) {
      const DWORD configStamp[4] = {
        configAttr.nFileSizeHigh, configAttr.nFileSizeLow,
        configAttr.ftLastWriteTime.dwLowDateTime, configAttr.ftLastWriteTime.dwHighDateTime
      };
      const BYTE* configStampBytes = reinterpret_cast<const BYTE*>(configStamp);
      unsigned long configHash = 2166136261u;
      for (size_t i = 0; i < sizeof(configStamp); ++i) {
        configHash ^= configStampBytes[i];
        configHash *= 16777619u;
      }
      snapshot.regHashConfigFile = configHash;
    }
  }

  int startupCount = 0;
  wchar_t startupPath[MAX_PATH];
  if (SHGetFolderPathW(nullptr, CSIDL_STARTUP, nullptr, 0, startupPath) == S_OK) {
    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW((std::wstring(startupPath) + L"\\*.*").c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
      do {
        if (wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0) {
          ++startupCount;
        }
      } while (FindNextFileW(hFind, &fd));
      FindClose(hFind);
    }
  }
  snapshot.startupFolderCount = startupCount;

  snapshot.envVarCount = 0;
  LPWCH envBlock = GetEnvironmentStringsW();
  if (envBlock) {
    LPWCH p = envBlock;
    while (*p) {
      ++snapshot.envVarCount;
      p += lstrlenW(p) + 1;
    }
    FreeEnvironmentStringsW(envBlock);
  }
}

}
