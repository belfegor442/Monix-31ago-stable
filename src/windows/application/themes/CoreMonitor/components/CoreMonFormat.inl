#pragma once
  static std::wstring PadRight(std::wstring text, std::size_t width) {
    if (text.size() >= width) {
      return text.substr(0, width);
    }
    text.append(width - text.size(), L' ');
    return text;
  }

  static std::wstring Fixed(double value, int decimals) {
    std::wostringstream out;
    out << std::fixed << std::setprecision(decimals) << value;
    return out.str();
  }

  static std::wstring ClockText() {
    SYSTEMTIME time {};
    GetLocalTime(&time);
    wchar_t buffer[32];
    swprintf_s(buffer, L"%02d:%02d:%02d", time.wHour, time.wMinute, time.wSecond);
    return buffer;
  }

  static std::wstring DateText() {
    SYSTEMTIME time {};
    GetLocalTime(&time);
    wchar_t buffer[32];
    swprintf_s(buffer, L"%02d/%02d/%04d", time.wMonth, time.wDay, time.wYear);
    return buffer;
  }

  static std::wstring OperatingSystemText() {
    static const std::wstring os = [] {
      using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
      HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
      const auto rtlGetVersion = ntdll
        ? reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion"))
        : nullptr;
      OSVERSIONINFOW version {};
      version.dwOSVersionInfoSize = sizeof(version);
      if (!rtlGetVersion || rtlGetVersion(&version) != 0) return std::wstring(L"WINDOWS UNKNOWN");
      if (version.dwMajorVersion == 10 && version.dwBuildNumber >= 22000) return std::wstring(L"WINDOWS 11");
      if (version.dwMajorVersion == 10) return std::wstring(L"WINDOWS 10");
      if (version.dwMajorVersion == 6 && version.dwMinorVersion == 3) return std::wstring(L"WINDOWS 8.1");
      if (version.dwMajorVersion == 6 && version.dwMinorVersion == 2) return std::wstring(L"WINDOWS 8");
      if (version.dwMajorVersion == 6 && version.dwMinorVersion == 1) return std::wstring(L"WINDOWS 7");
      if (version.dwMajorVersion == 6 && version.dwMinorVersion == 0) return std::wstring(L"WINDOWS VISTA");
      return L"WINDOWS " + std::to_wstring(version.dwMajorVersion) + L"." + std::to_wstring(version.dwMinorVersion);
    }();
    return os;
  }

  static std::wstring Hms(std::uint64_t seconds) {
    const std::uint64_t d = seconds / 86400ull;
    const std::uint64_t h = (seconds / 3600ull) % 24ull;
    const std::uint64_t m = (seconds / 60ull) % 60ull;
    const std::uint64_t s = seconds % 60ull;
    wchar_t buffer[32];
    if (d > 0) {
      swprintf_s(buffer, L"%llud %02llu:%02llu:%02llu",
        static_cast<unsigned long long>(d),
        static_cast<unsigned long long>(h),
        static_cast<unsigned long long>(m),
        static_cast<unsigned long long>(s));
    } else {
      swprintf_s(buffer, L"%02llu:%02llu:%02llu",
        static_cast<unsigned long long>(h),
        static_cast<unsigned long long>(m),
        static_cast<unsigned long long>(s));
    }
    return buffer;
  }

  static double BytesToGb(std::uint64_t bytes) {
    return static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0);
  }

  static std::wstring RateText(std::uint64_t bytesPerSec) {
    const double mb = static_cast<double>(bytesPerSec) / 1000000.0;
    return Fixed(mb, 1) + L" MB/s";
  }


  static std::wstring LinkSpeedText(std::uint64_t bitsPerSec) {
    if (bitsPerSec == 0) return L"N/A";
    if (bitsPerSec >= 1000000000ull) {
      return Fixed(static_cast<double>(bitsPerSec) / 1000000000.0, 1) + L" Gbps";
    }
    if (bitsPerSec >= 1000000ull) {
      return Fixed(static_cast<double>(bitsPerSec) / 1000000.0, 0) + L" Mbps";
    }
    if (bitsPerSec >= 1000ull) {
      return Fixed(static_cast<double>(bitsPerSec) / 1000.0, 0) + L" Kbps";
    }
    return std::to_wstring(bitsPerSec) + L" bps";
  }

  static double LinkUtilizationPercent(
      std::uint64_t bytesPerSec, std::uint64_t linkSpeedBitsPerSec) {
    if (linkSpeedBitsPerSec == 0) return 0.0;
    const double transmittedBitsPerSec = static_cast<double>(bytesPerSec) * 8.0;
    const double capacity = static_cast<double>(linkSpeedBitsPerSec);
    return std::clamp(transmittedBitsPerSec * 100.0 / capacity, 0.0, 100.0);
  }

  static std::wstring ShortText(std::wstring value, std::size_t limit) {
    if (value.size() <= limit) {
      return value;
    }
    if (limit <= 3) {
      return value.substr(0, limit);
    }
    return value.substr(0, limit - 3) + L"...";
  }
