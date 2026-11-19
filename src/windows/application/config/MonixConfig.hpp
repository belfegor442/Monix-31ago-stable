#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#include "../settings/MonixConfigTypes.hpp"
#include "../core/TextUtils.hpp"
#include "../settings/SettingsRegistry.hpp"

namespace monix {

struct FontEntry {
  std::wstring displayName;
  std::wstring filePath;
  std::wstring faceName;
};

inline std::wstring ReadTtfFaceName(const std::filesystem::path& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return L"";
  uint32_t header[3];
  f.read(reinterpret_cast<char*>(header), 12);
  if (f.gcount() != 12) return L"";
  uint16_t numTables = _byteswap_ushort(reinterpret_cast<uint16_t*>(&header[1])[0]);
  for (uint16_t i = 0; i < numTables; ++i) {
    uint32_t tag[4];
    f.read(reinterpret_cast<char*>(tag), 16);
    if (f.gcount() != 16) return L"";
    uint32_t tableTag = _byteswap_ulong(tag[0]);
    uint32_t tableLen = _byteswap_ulong(tag[3]);
    uint32_t tableOff = _byteswap_ulong(tag[2]);
    if (tableTag == 0x6E616D65) {
      std::streampos saved = f.tellg();
      f.seekg(tableOff);
      std::vector<char> buf(tableLen);
      f.read(buf.data(), tableLen);
      f.seekg(saved);
      if (tableLen < 6) return L"";
      uint16_t count = _byteswap_ushort(reinterpret_cast<uint16_t*>(buf.data())[1]);
      uint16_t strOff = _byteswap_ushort(reinterpret_cast<uint16_t*>(buf.data())[2]);
      for (uint16_t j = 0; j < count; ++j) {
        uint16_t rec[6];
        size_t off = 6 + j * 12;
        if (off + 12 > buf.size()) break;
        for (int k = 0; k < 6; ++k)
          rec[k] = _byteswap_ushort(reinterpret_cast<uint16_t*>(buf.data() + off)[k]);
        if (rec[0] == 3 && rec[1] == 1 && rec[3] == 4) {
          uint16_t nameLen = rec[4];
          uint16_t nameOff = rec[5];
          size_t start = strOff + nameOff;
          if (start + nameLen <= buf.size()) {
            std::wstring result(nameLen / 2, L'\0');
            for (uint16_t c = 0; c < nameLen / 2; ++c)
              result[c] = static_cast<wchar_t>(_byteswap_ushort(reinterpret_cast<uint16_t*>(buf.data() + start)[c]));
            return result;
          }
        }
      }
      for (uint16_t j = 0; j < count; ++j) {
        uint16_t rec[6];
        size_t off = 6 + j * 12;
        if (off + 12 > buf.size()) break;
        for (int k = 0; k < 6; ++k)
          rec[k] = _byteswap_ushort(reinterpret_cast<uint16_t*>(buf.data() + off)[k]);
        if (rec[0] == 1 && rec[1] == 0 && rec[3] == 1) {
          uint16_t nameLen = rec[4];
          uint16_t nameOff = rec[5];
          size_t start = strOff + nameOff;
          if (start + nameLen <= buf.size()) {
            std::wstring result(nameLen / 2, L'\0');
            for (uint16_t c = 0; c < nameLen / 2; ++c)
              result[c] = static_cast<wchar_t>(_byteswap_ushort(reinterpret_cast<uint16_t*>(buf.data() + start)[c]));
            return result;
          }
        }
      }
    }
  }
  return L"";
}

inline std::vector<FontEntry> ScanFontDirectory(const std::filesystem::path& fontsDir) {
  std::vector<FontEntry> result;
  std::error_code existsEc;
  if (!std::filesystem::exists(fontsDir, existsEc) || existsEc) return result;
  std::error_code iterEc;
  std::filesystem::recursive_directory_iterator it(
      fontsDir, std::filesystem::directory_options::skip_permission_denied, iterEc);
  const std::filesystem::recursive_directory_iterator end;
  while (!iterEc && it != end) {
    std::error_code entryEc;
    const bool regular = it->is_regular_file(entryEc);
    if (!entryEc && regular) {
      auto ext = it->path().extension().wstring();
      for (auto& c : ext) c = static_cast<wchar_t>(towlower(c));
      if (ext == L".ttf" || ext == L".otf") {
        std::wstring faceName = ReadTtfFaceName(it->path());
        if (faceName.empty()) faceName = it->path().stem().wstring();
        const auto normalizeFace = [](std::wstring value) {
          std::transform(value.begin(), value.end(), value.begin(),
            [](wchar_t ch) { return static_cast<wchar_t>(towupper(ch)); });
          return value;
        };
        const std::wstring normalizedFace = normalizeFace(faceName);
        const auto duplicate = std::find_if(result.begin(), result.end(), [&](const FontEntry& entry) {
          return normalizeFace(entry.faceName) == normalizedFace;
        });
        const std::wstring stem = it->path().stem().wstring();
        const auto hasBoldMarker = [](const std::wstring& value) {
          std::wstring upper = value;
          std::transform(upper.begin(), upper.end(), upper.begin(),
            [](wchar_t ch) { return static_cast<wchar_t>(towupper(ch)); });
          return upper.find(L"BOLD") != std::wstring::npos;
        };
        if (duplicate == result.end()) {
          result.push_back({ stem, it->path().wstring(), faceName });
        } else if (hasBoldMarker(it->path().stem().wstring()) &&
                   !hasBoldMarker(std::filesystem::path(duplicate->filePath).stem().wstring())) {
          *duplicate = { stem, it->path().wstring(), faceName };
        }
      }
    }
    it.increment(iterEc);
  }
  std::sort(result.begin(), result.end(), [](const FontEntry& a, const FontEntry& b) {
    return a.displayName < b.displayName;
  });
  return result;
}

struct AppPaths {
  std::filesystem::path rootDir;
  std::filesystem::path crtShaderFile;
  std::vector<std::filesystem::path> shaderFiles;
  std::filesystem::path fontsDir;
  std::filesystem::path fontFile;
  std::vector<FontEntry> fontList;
  std::filesystem::path soundDir;
  std::filesystem::path introWave;
  std::filesystem::path iconFile;
  std::filesystem::path configFile;
  std::filesystem::path logsDir;
  std::filesystem::path exportsDir;
  std::vector<std::filesystem::path> borderFiles;
  int shaderScanOmitted = 0;
};

struct CRTSettings {
  float curvature = 0.02f;
  float scanlineIntensity = 0.30f;
  float sharpness = 0.55f;
  float maskIntensity = 0.55f;
  float chromaticAberration = 0.03f;
  float rgbShift = 0.0f;
  float noise = 0.018f;
  float grain = 0.0f;
  float jitter = 0.0f;
  float flicker = 0.012f;
  float vignette = 0.22f;
  float subpixelMode = 0.0f;
  float bloom = 0.0f;
  float burnInIntensity = 0.0f;
  float burnInDecayRate = 1.0f;
};

inline CRTSettings BuildCrtSettings(const Config& cfg) {
  CRTSettings s;
  s.curvature = static_cast<float>(std::clamp(cfg.crtCurvatureStrength, 0.0, 0.6));
  s.scanlineIntensity = static_cast<float>(std::clamp(cfg.crtScanlineIntensity, 0.0, 0.6));
  s.sharpness = static_cast<float>(std::clamp(cfg.crtSharpness, 0.0, 1.0));
  s.maskIntensity = 0.55f;
  s.chromaticAberration = static_cast<float>(std::clamp(cfg.crtChromaticAberration, 0.0, 0.16));
  s.rgbShift = static_cast<float>(std::clamp(cfg.crtRgbShift, 0.0, 0.1));
  s.noise = static_cast<float>(std::clamp(cfg.crtNoiseAmount, 0.0, 0.1));
  s.grain = static_cast<float>(std::clamp(cfg.crtGrain, 0.0, 0.1));
  s.jitter = static_cast<float>(std::clamp(cfg.crtJitter, 0.0, 1.0));
  s.flicker = static_cast<float>(std::clamp(cfg.crtFlickerAmount, 0.0, 0.08));
  s.vignette = static_cast<float>(std::clamp(cfg.crtVignetteStrength, 0.0, 1.0));
  if (cfg.borderEnabled) {
    s.vignette *= 0.25f;
  }
  s.subpixelMode = static_cast<float>(std::clamp(cfg.crtSubpixelMode, 0.0, 1.0));
  s.bloom = static_cast<float>(std::clamp(cfg.crtBloom, 0.0, 0.5));
  s.burnInIntensity = static_cast<float>(std::clamp(cfg.crtBurnInIntensity, 0.0, 1.0));
  s.burnInDecayRate = static_cast<float>(std::clamp(cfg.crtBurnInDecayRate, 0.01, 10.0));
  return s;
}

inline bool HasRepoMarkers(const std::filesystem::path& candidate) {
  std::error_code ec;
  return std::filesystem::exists(candidate / "borders" / "CRT2.png", ec) && !ec &&
         std::filesystem::is_directory(candidate / "themes", ec) && !ec;
}

inline AppPaths ResolveAppPaths() {
  wchar_t modulePath[MAX_PATH] {};
  GetModuleFileNameW(nullptr, modulePath, MAX_PATH);
  const std::filesystem::path exeDir = std::filesystem::path(modulePath).parent_path();

  std::vector<std::filesystem::path> candidates;
  candidates.push_back(exeDir);
  if (!exeDir.parent_path().empty()) {
    candidates.push_back(exeDir.parent_path());
  }
  candidates.push_back(std::filesystem::current_path());
  if (!std::filesystem::current_path().parent_path().empty()) {
    candidates.push_back(std::filesystem::current_path().parent_path());
  }

  AppPaths paths;
  for (const auto& candidate : candidates) {
    if (HasRepoMarkers(candidate)) {
      paths.rootDir = candidate;
      break;
    }
  }

  if (paths.rootDir.empty()) {
    paths.rootDir = !exeDir.parent_path().empty() ? exeDir.parent_path() : exeDir;
  }


  paths.shaderFiles.clear();
  paths.shaderScanOmitted = 0;
  auto shadersDir = paths.rootDir / "Shaders";
  std::error_code shaderExistsEc;
  if (std::filesystem::exists(shadersDir, shaderExistsEc) && !shaderExistsEc) {
    std::error_code iterEc;
    std::filesystem::recursive_directory_iterator it(
        shadersDir, std::filesystem::directory_options::skip_permission_denied, iterEc);
    const std::filesystem::recursive_directory_iterator end;
    while (!iterEc && it != end) {
      std::error_code entryEc;
      const bool regular = it->is_regular_file(entryEc);
      if (entryEc) {
        ++paths.shaderScanOmitted;
      } else if (regular) {
        auto ext = it->path().extension().string();
        for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext == ".slangp" || ext == ".glslp") {
          paths.shaderFiles.push_back(it->path());
        }
      }
      it.increment(iterEc);
    }
    if (iterEc) {
      ++paths.shaderScanOmitted;
    }
    std::sort(paths.shaderFiles.begin(), paths.shaderFiles.end());
  } else if (shaderExistsEc) {
    ++paths.shaderScanOmitted;
  }
  if (!paths.shaderFiles.empty()) {
    paths.crtShaderFile = paths.shaderFiles[0];
    for (const auto& f : paths.shaderFiles) {
      if (f.stem().wstring() == L"MONIX_CRT") {
        paths.crtShaderFile = f;
        break;
      }
    }
    if (paths.crtShaderFile.stem().wstring() != L"MONIX_CRT") {
      for (const auto& f : paths.shaderFiles) {
        if (f.stem().wstring() != L"crt-geom") continue;
        paths.crtShaderFile = f;
        break;
      }
    }
  }
  paths.fontFile = paths.rootDir / "tools" / "vhs-gothic.ttf";
  paths.fontsDir = paths.rootDir / "fonts";
  paths.fontList = ScanFontDirectory(paths.fontsDir);
  if (paths.fontList.empty()) {
    paths.fontList = ScanFontDirectory(paths.rootDir / "themes");
  }
  if (paths.fontList.empty()) {
    paths.fontList.push_back({ L"Terminal", L"", L"Terminal" });
  }
  paths.soundDir = paths.rootDir / "Sound";
  paths.introWave = paths.rootDir / "intro.wav";
  paths.iconFile = paths.rootDir / "ico.ico";
  paths.configFile = paths.rootDir / "monix.ini";
  paths.logsDir = paths.rootDir / "logs";
  paths.exportsDir = paths.rootDir / "exports";
  const auto bordersDir = paths.rootDir / "borders";
  std::error_code bordersEc;
  const bool bordersDirOk =
      std::filesystem::exists(bordersDir, bordersEc) && !bordersEc &&
      std::filesystem::is_directory(bordersDir, bordersEc) && !bordersEc;
  if (bordersDirOk) {
    std::error_code iterEc;
    std::filesystem::directory_iterator it(bordersDir, iterEc);
    const std::filesystem::directory_iterator end;
    while (!iterEc && it != end) {
      std::error_code entryEc;
      const bool regular = it->is_regular_file(entryEc);
      if (!entryEc && regular) {
        auto ext = it->path().extension().wstring();
        for (auto& c : ext) c = static_cast<wchar_t>(towlower(c));
        if (ext == L".png" || ext == L".jpg" || ext == L".bmp") {
          paths.borderFiles.push_back(it->path());
        }
      }
      it.increment(iterEc);
    }
    std::sort(paths.borderFiles.begin(), paths.borderFiles.end());
  }
  return paths;
}

inline Config LoadConfigFromFile(const std::filesystem::path& configFile,
                                 std::vector<std::string>* rejectedKeys = nullptr) {
  Config cfg;
  std::ifstream input(configFile);
  if (!input) return cfg;

  std::string line;
  while (std::getline(input, line)) {
    line = TrimAscii(line);
    if (line.empty() || line[0] == ';' || line[0] == '#') continue;
    const auto separator = line.find('=');
    if (separator == std::string::npos) continue;

    const std::string key = ToLowerAscii(TrimAscii(line.substr(0, separator)));
    const std::string value = TrimAscii(line.substr(separator + 1));

    if (key == "border_image") {
      cfg.borderImage = Utf8ToWide(value);
    } else if (key == "log_buffer_size") {
      int parsed = 0;
      if (TryParseInt(value, parsed)) {
        cfg.logBufferSize = std::clamp(parsed, 64, 800);
      }
    } else if (key == "log_max_file_bytes") {
      UINT parsed = 0;
      if (TryParseUInt(value, parsed)) {
        cfg.logMaxFileBytes = std::clamp<std::uint64_t>(parsed, 65536ull, 32ull * 1024ull * 1024ull);
      }
    } else if (key == "user_id") {
      cfg.userId = Utf8ToWide(value);
    } else if (key == "update_server") {
      cfg.updateServer = Utf8ToWide(value);
    } else {
      if (!RegistryLoadSetting(key, value, cfg) && rejectedKeys) {
        rejectedKeys->push_back(key);
      }
    }
  }
  return cfg;
}

inline bool SaveConfigToFile(const std::filesystem::path& configFile, const Config& cfg) {
  std::vector<std::pair<std::string, std::string>> preservedExtras;
  std::vector<std::string> preservedComments;
  const auto& registry = GetSettingsRegistry();
  if (std::filesystem::exists(configFile)) {
    std::ifstream input(configFile);
    std::string line;
    while (std::getline(input, line)) {
      const std::string bare = TrimAscii(line);
      if (bare.empty()) continue;
      // Keep user comments and section headers; only skip the header this
      // function re-emits itself so it does not duplicate on every save.
      if (bare[0] == ';' || bare[0] == '#' || bare[0] == '[') {
        if (bare.find("Monix runtime configuration") == std::string::npos &&
            bare.find("Settings can be edited live") == std::string::npos &&
            bare.find("Preserved keys (managed by other subsystems)") == std::string::npos) {
          preservedComments.push_back(bare);
        }
        continue;
      }
      auto eq = bare.find('=');
      if (eq == std::string::npos) continue;
      const std::string key = TrimAscii(bare.substr(0, eq));
      const std::string lowerKey = ToLowerAscii(key);
      bool isKnown = false;
      for (const auto& def : registry) {
        if (def.configKey && lowerKey == def.configKey) {
          isKnown = true;
          break;
        }
      }
      // These keys are serialized outside the settings registry.
      if (lowerKey == "border_image" || lowerKey == "log_buffer_size" ||
          lowerKey == "log_max_file_bytes" || lowerKey == "user_id" ||
          lowerKey == "update_server") {
        isKnown = true;
      }

      if (!isKnown) {
        preservedExtras.push_back({key, TrimAscii(bare.substr(eq + 1))});
      }
    }
  }

  std::ofstream output(configFile, std::ios::trunc);
  if (!output) return false;

  output << "; Monix runtime configuration\n";
  output << "; Settings can be edited live from the Settings tab or reloaded with F5.\n\n";

  for (const auto& def : registry) {
    RegistrySaveSetting(def.id, cfg, output);
  }

  output << "\nborder_image=" << WideToUtf8(cfg.borderImage) << "\n";
  output << "log_buffer_size=" << cfg.logBufferSize << "\n";
  output << "log_max_file_bytes=" << cfg.logMaxFileBytes << "\n";
  output << "user_id=" << WideToUtf8(cfg.userId) << "\n";
  output << "update_server=" << WideToUtf8(cfg.updateServer) << "\n";

  if (!preservedExtras.empty()) {
    output << "\n; Preserved keys (managed by other subsystems)\n";
    for (const auto& [k, v] : preservedExtras) {
      output << k << "=" << v << "\n";
    }
  }

  if (!preservedComments.empty()) {
    output << "\n";
    for (const auto& c : preservedComments) {
      output << c << "\n";
    }
  }

  output.close();
  return !output.fail();
}

inline void WriteDefaultConfigIfMissing(const std::filesystem::path& configFile) {
  if (std::filesystem::exists(configFile)) {
    return;
  }

  std::ofstream output(configFile);
  output << "; Monix runtime configuration\n";
  output << "; Settings can be edited live from the Settings tab or reloaded with F5.\n";
  output << "delay_ms=75\n";
  output << "frame_interval_ms=33\n";
  output << "font_scale=1.12\n";
  output << "log_buffer_size=480\n";
  output << "log_visible_lines=26\n";
  output << "log_level=0\n";
  output << "log_view=0\n";
  output << "log_milliseconds=true\n";
  output << "log_json_enabled=true\n";
  output << "log_plain_enabled=true\n";
  output << "log_flush_interval_ms=1200\n";
  output << "log_max_file_bytes=1048576\n";
  output << "log_retention_days=7\n";
  output << "log_deduplicate=true\n";
  output << "pause_live_logs=false\n";
  output << "notifications_enabled=true\n";
  output << "sound_enabled=true\n";
  output << "notification_duration_ms=4200\n";
  output << "notification_max_stack=4\n";
  output << "analytics_history_enabled=true\n";
  output << "history_capacity=120\n";
  output << "user_id=local\n";
  output << "update_server=https://127.0.0.1:8080\n";
  output << "intro_enabled=true\n";
  output << "intro_step_px=18\n";
  output << "intro_hold_ms=1050\n";
  output << "intro_credit_delay_ms=260\n";
  output << "crt_enabled=false\n";
  output << "crt_scanline_spacing=3\n";
  output << "crt_ghost_offset=1\n";
  output << "crt_curvature_strength=0.0\n";
  output << "crt_scanline_intensity=0.0\n";
  output << "crt_chromatic_aberration=0.0\n";
  output << "crt_phosphor_glow=0.0\n";
  output << "crt_flicker_amount=0.0\n";
  output << "crt_noise_amount=0.0\n";
  output << "crt_vignette_strength=0.0\n";
  output << "crt_sharpness=0.0\n";
  output << "crt_rgb_shift=0.0\n";
  output << "crt_grain=0.0\n";
  output << "crt_jitter=0.0\n";
  output << "crt_subpixel_mode=0.0\n";
  output << "crt_bloom=0.0\n";
  output << "crt_burn_in_enabled=false\n";
  output << "crt_burn_in_intensity=0.0\n";
  output << "crt_burn_in_decay_rate=1.0\n";
}

inline std::wstring GenerateSessionId() {
  SYSTEMTIME time {};
  GetLocalTime(&time);
  wchar_t buffer[96];
  swprintf(
    buffer,
    96,
    L"MONIX-%04d%02d%02d-%02d%02d%02d-%lu",
    time.wYear,
    time.wMonth,
    time.wDay,
    time.wHour,
    time.wMinute,
    time.wSecond,
    static_cast<unsigned long>(GetCurrentProcessId()));
  return buffer;
}

}
