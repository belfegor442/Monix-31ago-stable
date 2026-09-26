#pragma once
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
    swprintf_s(buffer, L"%04d-%02d-%02d", time.wYear, time.wMonth, time.wDay);
    return buffer;
  }

  static std::wstring DateTimeText() {
    return DateText() + L"  " + ClockText();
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

  static double PercentOr(double value, double fallback) {
    if (std::isfinite(value) && value > 0.001) {
      return std::clamp(value, 0.0, 100.0);
    }
    return fallback;
  }

  static double BytesToGb(std::uint64_t bytes) {
    return static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0);
  }

  static std::wstring RateText(std::uint64_t bytesPerSec, double fallbackMb) {
    double mb = bytesPerSec > 0 ? static_cast<double>(bytesPerSec) / (1024.0 * 1024.0) : fallbackMb;
    std::wostringstream out;
    out << std::fixed << std::setprecision(1) << mb << L" MB/s";
    return out.str();
  }

  static std::wstring RateTextShort(std::uint64_t bytesPerSec, double fallbackMb) {
    double mb = bytesPerSec > 0 ? static_cast<double>(bytesPerSec) / (1024.0 * 1024.0) : fallbackMb;
    std::wostringstream out;
    out << std::fixed << std::setprecision(1) << mb << L"M";
    return out.str();
  }

  static std::wstring Fixed(double value, int decimals) {
    std::wostringstream out;
    out << std::fixed << std::setprecision(decimals) << value;
    return out.str();
  }

  static std::wstring ShortText(std::wstring value, std::size_t limit) {
    if (value.size() <= limit) return value;
    if (limit <= 3) return value.substr(0, limit);
    return value.substr(0, limit - 3) + L"...";
  }

  static std::wstring FormatBytes(std::uint64_t bytes) {
    if (bytes >= 1073741824ull) {
      return Fixed(static_cast<double>(bytes) / 1073741824.0, 1) + L"GB";
    }
    if (bytes >= 1048576ull) {
      return Fixed(static_cast<double>(bytes) / 1048576.0, 0) + L"MB";
    }
    if (bytes >= 1024ull) {
      return Fixed(static_cast<double>(bytes) / 1024.0, 0) + L"KB";
    }
    return std::to_wstring(bytes) + L"B";
  }

  static std::wstring FixedWidthNumber(int value, int width) {
    std::wostringstream out;
    out << std::setw(width) << std::setfill(L'0') << (std::max)(0, value);
    return out.str();
  }

  static const Snapshot& SnapshotOrDefault(const CoreMonitorThemeContext& ctx) {
    static const Snapshot fallback {};
    return ctx.snapshot ? *ctx.snapshot : fallback;
  }

  static COLORREF ThresholdColor(double pct) {
    if (pct >= 85.0) return kWin98Red;
    if (pct >= 65.0) return RGB(180, 120, 0);
    return kWin98Black;
  }

  static COLORREF SeverityColor(const std::wstring& text) {
    if (text.find(L"WARN") != std::wstring::npos || text.find(L"[W]") != std::wstring::npos) return RGB(180, 120, 0);
    if (text.find(L"ERROR") != std::wstring::npos || text.find(L"FAIL") != std::wstring::npos || text.find(L"[E]") != std::wstring::npos) return kWin98Red;
    return kWin98Black;
  }

