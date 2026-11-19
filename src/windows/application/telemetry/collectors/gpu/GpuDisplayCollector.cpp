#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <Wbemidl.h>
#include <comdef.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "GpuDisplayCollector.hpp"

#pragma comment(lib, "wbemuuid.lib")

namespace monix {
namespace {

std::wstring ReadWmiString(IWbemClassObject* object, const wchar_t* property) {
  if (!object) return {};
  VARIANT value;
  VariantInit(&value);
  std::wstring result;
  if (SUCCEEDED(object->Get(property, 0, &value, nullptr, nullptr)) &&
      value.vt == VT_BSTR && value.bstrVal) {
    result.assign(value.bstrVal, SysStringLen(value.bstrVal));
  }
  VariantClear(&value);
  return result;
}

std::uint64_t ReadWmiUnsigned(IWbemClassObject* object, const wchar_t* property) {
  if (!object) return 0;
  VARIANT value;
  VariantInit(&value);
  std::uint64_t result = 0;
  if (SUCCEEDED(object->Get(property, 0, &value, nullptr, nullptr))) {
    switch (value.vt) {
      case VT_UI1: result = value.bVal; break;
      case VT_UI2: result = value.uiVal; break;
      case VT_UI4:
      case VT_UINT: result = value.ulVal; break;
      case VT_UI8: result = value.ullVal; break;
      case VT_I1: if (value.cVal > 0) result = static_cast<std::uint64_t>(value.cVal); break;
      case VT_I2: if (value.iVal > 0) result = static_cast<std::uint64_t>(value.iVal); break;
      case VT_I4:
      case VT_INT: if (value.lVal > 0) result = static_cast<std::uint64_t>(value.lVal); break;
      case VT_I8: if (value.llVal > 0) result = static_cast<std::uint64_t>(value.llVal); break;
      default: break;
    }
  }
  VariantClear(&value);
  return result;
}

std::wstring Upper(std::wstring value) {
  for (wchar_t& ch : value) {
    if (ch >= L'a' && ch <= L'z') ch = static_cast<wchar_t>(ch - (L'a' - L'A'));
  }
  return value;
}

int AdapterPreference(const std::wstring& name, const std::wstring& pnpDeviceId) {
  const std::wstring upperName = Upper(name);
  const std::wstring upperPnp = Upper(pnpDeviceId);
  if (upperPnp.find(L"VEN_10DE") != std::wstring::npos ||
      upperName.find(L"NVIDIA") != std::wstring::npos) return 300;
  if (upperPnp.find(L"VEN_1002") != std::wstring::npos ||
      upperName.find(L"RADEON") != std::wstring::npos) return 200;
  if (upperPnp.find(L"VEN_8086") != std::wstring::npos ||
      upperName.find(L"INTEL") != std::wstring::npos) return 100;
  return 0;
}

}  // namespace

void CollectGpuDisplayInfo(Snapshot& snapshot) {
  HRESULT initResult = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  const bool uninitializeCom = SUCCEEDED(initResult);
  const bool comAvailable = uninitializeCom || initResult == RPC_E_CHANGED_MODE;

  if (comAvailable) {
    IWbemLocator* locator = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER,
      IID_IWbemLocator, reinterpret_cast<void**>(&locator));
    if (SUCCEEDED(hr) && locator) {
      IWbemServices* services = nullptr;
      hr = locator->ConnectServer(_bstr_t(L"ROOT\\CIMV2"), nullptr, nullptr, nullptr,
        0, nullptr, nullptr, &services);
      if (SUCCEEDED(hr) && services) {
        hr = CoSetProxyBlanket(services, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
          RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE);

        IEnumWbemClassObject* enumerator = nullptr;
        if (SUCCEEDED(hr)) {
          hr = services->ExecQuery(_bstr_t(L"WQL"),
            _bstr_t(L"SELECT Name, DriverVersion, AdapterRAM, PNPDeviceID FROM Win32_VideoController"),
            WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, nullptr, &enumerator);
        }

        if (SUCCEEDED(hr) && enumerator) {
          std::wstring selectedName;
          std::wstring selectedDriver;
          std::uint64_t selectedMemory = 0;
          int selectedPreference = -1;

          for (;;) {
            IWbemClassObject* object = nullptr;
            ULONG returned = 0;
            const HRESULT nextResult = enumerator->Next(WBEM_INFINITE, 1, &object, &returned);
            if (nextResult != S_OK || returned == 0 || !object) break;

            const std::wstring name = ReadWmiString(object, L"Name");
            const std::wstring driver = ReadWmiString(object, L"DriverVersion");
            const std::wstring pnpId = ReadWmiString(object, L"PNPDeviceID");
            const std::uint64_t memory = ReadWmiUnsigned(object, L"AdapterRAM");
            const int preference = AdapterPreference(name, pnpId);

            if (!name.empty() &&
                (preference > selectedPreference ||
                 (preference == selectedPreference && memory > selectedMemory))) {
              selectedName = name;
              selectedDriver = driver;
              selectedMemory = memory;
              selectedPreference = preference;
            }
            object->Release();
          }

          if (!selectedName.empty()) snapshot.gpuModel = std::move(selectedName);
          if (!selectedDriver.empty()) snapshot.gpuDriverVersion = std::move(selectedDriver);
          if (selectedMemory > 0 && snapshot.gpuVramTotalBytes == 0) {
            snapshot.gpuVramTotalBytes = selectedMemory;
          }
          enumerator->Release();
        }
        services->Release();
      }
      locator->Release();
    }
  }

  if (uninitializeCom) CoUninitialize();

  snapshot.displayMonitorCount = 0;
  snapshot.displayNames.clear();
  DISPLAY_DEVICEW adapter {};
  adapter.cb = sizeof(adapter);
  for (DWORD adapterIndex = 0;
       EnumDisplayDevicesW(nullptr, adapterIndex, &adapter, 0);
       ++adapterIndex) {
    if ((adapter.StateFlags & DISPLAY_DEVICE_ACTIVE) != 0) {
      if (snapshot.gpuModel.empty() && adapter.DeviceString[0] != L'\0') {
        snapshot.gpuModel = adapter.DeviceString;
      }

      DISPLAY_DEVICEW monitor {};
      monitor.cb = sizeof(monitor);
      bool foundMonitor = false;
      for (DWORD monitorIndex = 0;
           EnumDisplayDevicesW(adapter.DeviceName, monitorIndex, &monitor, 0);
           ++monitorIndex) {
        if ((monitor.StateFlags & DISPLAY_DEVICE_ACTIVE) != 0) {
          ++snapshot.displayMonitorCount;
          snapshot.displayNames.insert(monitor.DeviceString[0] != L'\0'
            ? monitor.DeviceString : monitor.DeviceName);
          foundMonitor = true;
        }
        monitor.cb = sizeof(monitor);
      }

      if (!foundMonitor) {
        ++snapshot.displayMonitorCount;
        snapshot.displayNames.insert(adapter.DeviceName);
      }
    }
    adapter.cb = sizeof(adapter);
  }

  DEVMODEW displayMode {};
  displayMode.dmSize = sizeof(displayMode);
  if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &displayMode)) {
    snapshot.displayWidth = displayMode.dmPelsWidth;
    snapshot.displayHeight = displayMode.dmPelsHeight;
    snapshot.displayRefreshRateHz = displayMode.dmDisplayFrequency;
    snapshot.displayBitsPerPel = displayMode.dmBitsPerPel;
  }

  HKEY graphicsKey = nullptr;
  if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
      L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers",
      0, KEY_READ, &graphicsKey) == ERROR_SUCCESS) {
    DWORD tdrLevel = 3;
    DWORD dataSize = sizeof(tdrLevel);
    RegQueryValueExW(graphicsKey, L"TdrLevel", nullptr, nullptr,
      reinterpret_cast<BYTE*>(&tdrLevel), &dataSize);
    snapshot.tdrLevel = static_cast<int>(tdrLevel);
    RegCloseKey(graphicsKey);
  }

  HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
  if (dwm) {
    using DwmIsCompositionEnabledFn = HRESULT (WINAPI*)(BOOL*);
    auto isCompositionEnabled = reinterpret_cast<DwmIsCompositionEnabledFn>(
      GetProcAddress(dwm, "DwmIsCompositionEnabled"));
    if (isCompositionEnabled) {
      BOOL enabled = FALSE;
      if (SUCCEEDED(isCompositionEnabled(&enabled))) {
        snapshot.desktopCompositionEnabled = enabled ? 1 : 0;
      }
    }
    FreeLibrary(dwm);
  }
}

}
