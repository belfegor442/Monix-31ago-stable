#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <array>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <utility>
#include <vector>
#include <bcrypt.h>

#pragma comment(lib, "Bcrypt.lib")

namespace Monix {
namespace Security {

enum class AuthState {
  Idle,
  LoginOverlay,
  LockedOut,
  Authenticated
};

struct AuthConfig {
  std::wstring configPath;
  std::wstring storedHash;
  int maxAttempts = 5;
  int lockoutDurationMs = 30000;
};

class AuthManager {
public:
  AuthManager() = default;

  void Init(const std::wstring& configPath) {
    config_.configPath = configPath;
    LoadConfig();
  }

  AuthState GetState() const { return state_; }
  const AuthConfig& GetConfig() const { return config_; }
  bool HasPassword() const { return !config_.storedHash.empty(); }
  bool IsLockedOut() const {
    if (state_ != AuthState::LockedOut) return false;
    ULONGLONG elapsed = GetTickCount64() - lockoutStartMs_;
    return elapsed < static_cast<ULONGLONG>(config_.lockoutDurationMs);
  }

  bool HandlePasswordEntry(const std::wstring& input, std::wstring& outMsg) {
    if (input.empty()) {
      outMsg = L"Password cannot be empty.";
      return false;
    }

    if (config_.storedHash.empty()) {
      std::wstring newHash;
      if (!HashPassword(input, newHash)) {
        outMsg = L"Unable to securely store the password.";
        return false;
      }
      config_.storedHash = std::move(newHash);
      if (!SaveConfig()) {
        config_.storedHash.clear();
        outMsg = L"Unable to save the password configuration.";
        return false;
      }
      state_ = AuthState::Authenticated;
      outMsg = L"Password set. Access granted.";
      return true;
    }

    if (IsLockedOut()) {
      ULONGLONG remaining = config_.lockoutDurationMs - (GetTickCount64() - lockoutStartMs_);
      wchar_t buf[128];
      _snwprintf_s(buf, _countof(buf), _TRUNCATE, L"Account locked. Try again in %llu seconds.", remaining / 1000);
      outMsg = buf;
      return false;
    }

    bool matches = false;
    bool needsUpgrade = false;
    if (!VerifyPassword(input, config_.storedHash, matches, needsUpgrade)) {
      outMsg = L"Unable to verify the stored password securely.";
      return false;
    }
    if (matches) {
      if (needsUpgrade) {
        std::wstring upgradedHash;
        if (!HashPassword(input, upgradedHash)) {
          outMsg = L"Unable to upgrade the stored password securely.";
          return false;
        }
        const std::wstring previousHash = config_.storedHash;
        config_.storedHash = std::move(upgradedHash);
        if (!SaveConfig()) {
          config_.storedHash = previousHash;
          outMsg = L"Unable to save the upgraded password.";
          return false;
        }
      }
      attemptCount_ = 0;
      state_ = AuthState::Authenticated;
      outMsg = L"Access granted.";
      return true;
    }

    attemptCount_++;
    if (attemptCount_ >= config_.maxAttempts) {
      state_ = AuthState::LockedOut;
      lockoutStartMs_ = GetTickCount64();
      outMsg = L"Too many failed attempts. Account locked.";
    } else {
      wchar_t buf[128];
      _snwprintf_s(buf, _countof(buf), _TRUNCATE,
        L"Invalid password. %d attempts remaining.", config_.maxAttempts - attemptCount_);
      outMsg = buf;
    }
    return false;
  }

  bool ResetPassword() {
    const std::wstring previousHash = config_.storedHash;
    config_.storedHash.clear();
    if (!SaveConfig()) {
      config_.storedHash = previousHash;
      return false;
    }
    attemptCount_ = 0;
    state_ = AuthState::LoginOverlay;
    return true;
  }

  void ShowLogin() { state_ = AuthState::LoginOverlay; }

private:
  void LoadConfig() {
    if (!std::filesystem::exists(config_.configPath)) return;
    std::wifstream f(config_.configPath.c_str());
    if (!f.is_open()) return;
    std::wstring line;
    while (std::getline(f, line)) {
      auto pos = line.find(L'=');
      if (pos == std::wstring::npos) continue;
      std::wstring key = line.substr(0, pos);
      std::wstring val = line.substr(pos + 1);
      if (key == L"auth_hash") {
        config_.storedHash = val;
      }
    }
  }

  bool SaveConfig() {
    std::wstring content;
    if (std::filesystem::exists(config_.configPath)) {
      std::wifstream fin(config_.configPath.c_str());
      if (!fin.is_open()) return false;
      std::wstring line;
      while (std::getline(fin, line)) {
        auto pos = line.find(L'=');
        if (pos != std::wstring::npos) {
          std::wstring key = line.substr(0, pos);
          if (key != L"auth_hash") {
            content += line + L"\n";
          }
        }
      }
    }
    content += L"auth_hash=" + config_.storedHash + L"\n";
    std::wofstream fout(config_.configPath.c_str());
    if (!fout.is_open()) return false;
    fout << content;
    return fout.good();
  }

  static std::wstring ToHex(const UCHAR* bytes, std::size_t size) {
    static constexpr wchar_t digits[] = L"0123456789abcdef";
    std::wstring result;
    result.reserve(size * 2);
    for (std::size_t i = 0; i < size; ++i) {
      result.push_back(digits[bytes[i] >> 4]);
      result.push_back(digits[bytes[i] & 0x0f]);
    }
    return result;
  }

  static bool FromHex(const std::wstring& text, UCHAR* bytes, std::size_t size) {
    if (text.size() != size * 2) return false;
    auto decode = [](wchar_t ch) -> int {
      if (ch >= L'0' && ch <= L'9') return ch - L'0';
      if (ch >= L'a' && ch <= L'f') return ch - L'a' + 10;
      if (ch >= L'A' && ch <= L'F') return ch - L'A' + 10;
      return -1;
    };
    for (std::size_t i = 0; i < size; ++i) {
      const int high = decode(text[i * 2]);
      const int low = decode(text[i * 2 + 1]);
      if (high < 0 || low < 0) return false;
      bytes[i] = static_cast<UCHAR>((high << 4) | low);
    }
    return true;
  }

  static bool HashSha256(const std::wstring& password, std::array<UCHAR, 32>& result) {
    if (password.size() > (std::numeric_limits<ULONG>::max)() / sizeof(wchar_t)) return false;
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) {
      return false;
    }
    if (BCryptCreateHash(hAlg, &hHash, nullptr, 0, nullptr, 0, 0) < 0) {
      BCryptCloseAlgorithmProvider(hAlg, 0);
      return false;
    }

    const ULONG passwordBytes = static_cast<ULONG>(password.size() * sizeof(wchar_t));
    const bool ok =
        BCryptHashData(
          hHash,
          reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(password.data())),
          passwordBytes,
          0) >= 0 &&
        BCryptFinishHash(hHash, result.data(), static_cast<ULONG>(result.size()), 0) >= 0;
    BCryptDestroyHash(hHash);
    BCryptCloseAlgorithmProvider(hAlg, 0);
    return ok;
  }

  static bool HashPassword(const std::wstring& password, std::wstring& encoded) {
    constexpr ULONG iterations = 600000;
    std::array<UCHAR, 16> salt{};
    std::array<UCHAR, 32> hash{};
    if (BCryptGenRandom(
          nullptr, salt.data(), static_cast<ULONG>(salt.size()),
          BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0 ||
        password.size() > (std::numeric_limits<ULONG>::max)() / sizeof(wchar_t)) {
      return false;
    }
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    if (BCryptOpenAlgorithmProvider(
          &hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) < 0) {
      return false;
    }
    const ULONG passwordBytes = static_cast<ULONG>(password.size() * sizeof(wchar_t));
    const NTSTATUS status = BCryptDeriveKeyPBKDF2(
        hAlg,
        reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(password.data())),
        passwordBytes,
        salt.data(),
        static_cast<ULONG>(salt.size()),
        iterations,
        hash.data(),
        static_cast<ULONG>(hash.size()),
        0);
    BCryptCloseAlgorithmProvider(hAlg, 0);
    if (status < 0) return false;
    encoded = L"pbkdf2-sha256$" + std::to_wstring(iterations) + L"$" +
        ToHex(salt.data(), salt.size()) + L"$" + ToHex(hash.data(), hash.size());
    return true;
  }

  static bool ConstantTimeEqual(const UCHAR* left, const UCHAR* right, std::size_t size) {
    volatile UCHAR difference = 0;
    for (std::size_t i = 0; i < size; ++i) {
      difference = static_cast<UCHAR>(difference | (left[i] ^ right[i]));
    }
    return difference == 0;
  }

  static bool VerifyPassword(
      const std::wstring& input,
      const std::wstring& storedHash,
      bool& matches,
      bool& needsUpgrade) {
    matches = false;
    needsUpgrade = false;
    constexpr wchar_t prefix[] = L"pbkdf2-sha256$";
    if (storedHash.compare(0, std::size(prefix) - 1, prefix) == 0) {
      const std::size_t iterationEnd = storedHash.find(L'$', std::size(prefix) - 1);
      const std::size_t saltEnd =
          iterationEnd == std::wstring::npos ? iterationEnd : storedHash.find(L'$', iterationEnd + 1);
      if (iterationEnd == std::wstring::npos || saltEnd == std::wstring::npos) return false;
      const std::wstring iterationText =
          storedHash.substr(std::size(prefix) - 1, iterationEnd - (std::size(prefix) - 1));
      wchar_t* end = nullptr;
      const unsigned long iterations = std::wcstoul(iterationText.c_str(), &end, 10);
      if (end == iterationText.c_str() || *end != L'\0' ||
          iterations < 100000 || iterations > 5000000 ||
          storedHash.find(L'$', saltEnd + 1) != std::wstring::npos) {
        return false;
      }
      std::array<UCHAR, 16> salt{};
      std::array<UCHAR, 32> expected{};
      std::array<UCHAR, 32> actual{};
      if (!FromHex(storedHash.substr(iterationEnd + 1, saltEnd - iterationEnd - 1),
                   salt.data(), salt.size()) ||
          !FromHex(storedHash.substr(saltEnd + 1), expected.data(), expected.size()) ||
          input.size() > (std::numeric_limits<ULONG>::max)() / sizeof(wchar_t)) {
        return false;
      }
      BCRYPT_ALG_HANDLE hAlg = nullptr;
      if (BCryptOpenAlgorithmProvider(
            &hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) < 0) {
        return false;
      }
      const ULONG inputBytes = static_cast<ULONG>(input.size() * sizeof(wchar_t));
      const NTSTATUS status = BCryptDeriveKeyPBKDF2(
          hAlg,
          reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(input.data())),
          inputBytes,
          salt.data(),
          static_cast<ULONG>(salt.size()),
          static_cast<ULONG>(iterations),
          actual.data(),
          static_cast<ULONG>(actual.size()),
          0);
      BCryptCloseAlgorithmProvider(hAlg, 0);
      if (status < 0) return false;
      matches = ConstantTimeEqual(actual.data(), expected.data(), actual.size());
      return true;
    }

    std::array<UCHAR, 32> legacyHash{};
    std::array<UCHAR, 32> actualHash{};
    if (storedHash.size() != legacyHash.size() * 2 ||
        !FromHex(storedHash, legacyHash.data(), legacyHash.size()) ||
        !HashSha256(input, actualHash)) {
      return false;
    }
    matches = ConstantTimeEqual(actualHash.data(), legacyHash.data(), actualHash.size());
    needsUpgrade = matches;
    return true;
  }

  AuthConfig config_;
  AuthState state_ = AuthState::LoginOverlay;
  int attemptCount_ = 0;
  ULONGLONG lockoutStartMs_ = 0;
};

} // namespace Security
} // namespace Monix
