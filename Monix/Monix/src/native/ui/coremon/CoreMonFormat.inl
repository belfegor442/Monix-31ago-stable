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
    return Fixed(mb, 1) + L" MB/s";
  }

  static std::wstring RateTextShort(std::uint64_t bytesPerSec, double fallbackMb) {
    double mb = bytesPerSec > 0 ? static_cast<double>(bytesPerSec) / (1024.0 * 1024.0) : fallbackMb;
    return Fixed(mb, 1) + L"M";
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

