#include <iostream>
#include <chrono>
#include <algorithm>
#include <vector>
#include <windows.h>
#include <psapi.h>
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "advapi32.lib")
int main() {
    auto t0 = std::chrono::steady_clock::now();

    // Test EnumDeviceDrivers
    DWORD needed = 0;
    EnumDeviceDrivers(nullptr, 0, &needed);
    auto t1 = std::chrono::steady_clock::now();
    std::cerr << "EnumDeviceDrivers (1st call): " << std::chrono::duration_cast<std::chrono::milliseconds>(t1-t0).count() << " ms, needed=" << needed << std::endl;
    const DWORD capacity = needed / sizeof(LPVOID);
    if (capacity == 0) {
        std::cerr << "EnumDeviceDrivers did not report a valid buffer size." << std::endl;
        return 1;
    }

    std::vector<LPVOID> bases(capacity);
    DWORD neededAfterCall = 0;
    const DWORD bufferBytes = static_cast<DWORD>(bases.size() * sizeof(LPVOID));
    if (!EnumDeviceDrivers(bases.data(), bufferBytes, &neededAfterCall)) {
        std::cerr << "EnumDeviceDrivers failed: " << GetLastError() << std::endl;
        return 1;
    }
    const DWORD actualCount =
        (std::min)(capacity, static_cast<DWORD>(neededAfterCall / sizeof(LPVOID)));
    auto t2 = std::chrono::steady_clock::now();
    std::cerr << "EnumDeviceDrivers (2nd call): " << std::chrono::duration_cast<std::chrono::milliseconds>(t2-t1).count() << " ms, drivers=" << actualCount << std::endl;

    // Test registry enumeration
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services", 0, KEY_READ, &key) != ERROR_SUCCESS) {
        std::cerr << "Could not open the services registry key." << std::endl;
        return 1;
    }
    DWORD subkeys = 0;
    if (RegQueryInfoKeyW(key, nullptr, nullptr, nullptr, &subkeys, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) {
        RegCloseKey(key);
        std::cerr << "Could not query the services registry key." << std::endl;
        return 1;
    }
    auto t3 = std::chrono::steady_clock::now();
    std::cerr << "Registry open + query: " << std::chrono::duration_cast<std::chrono::milliseconds>(t3-t2).count() << " ms, subkeys=" << subkeys << std::endl;

    // Enumerate a few
    int count_drv = 0;
    for (DWORD i = 0; i < subkeys; i++) {
        wchar_t name[256]{}; DWORD len = 256;
        if (RegEnumKeyExW(key, i, name, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) continue;
        HKEY svckey = nullptr;
        if (RegOpenKeyExW(key, name, 0, KEY_READ, &svckey) != ERROR_SUCCESS) continue;
        DWORD type = 0, sz = sizeof(type);
        const LONG queryResult =
            RegQueryValueExW(svckey, L"Type", nullptr, nullptr, reinterpret_cast<LPBYTE>(&type), &sz);
        RegCloseKey(svckey);
        if (queryResult == ERROR_SUCCESS && (type & 0x1)) count_drv++;
    }
    RegCloseKey(key);
    auto t4 = std::chrono::steady_clock::now();
    std::cerr << "Registry full scan: " << std::chrono::duration_cast<std::chrono::milliseconds>(t4-t3).count() << " ms, kernel drivers=" << count_drv << std::endl;

    return 0;
}
