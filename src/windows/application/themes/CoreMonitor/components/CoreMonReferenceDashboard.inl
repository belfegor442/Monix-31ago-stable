#pragma once

  static constexpr COLORREF kRefPanel = RGB(0, 9, 2);
  static constexpr COLORREF kRefLine = RGB(58, 154, 44);
  static constexpr COLORREF kRefInnerLine = RGB(23, 82, 26);
  static constexpr COLORREF kRefGreen = RGB(110, 222, 80);
  static constexpr COLORREF kRefBright = RGB(151, 245, 112);
  static constexpr COLORREF kRefDim = RGB(57, 151, 45);
  static constexpr COLORREF kRefGrid = RGB(13, 48, 15);

  struct ReferenceFixtureData {
    Snapshot snapshot;
    SessionCounters counters;
    std::vector<LogEntry> logs;
    std::vector<LogEntry> events;
    std::vector<DashboardTelemetrySample> dashboard;
    std::vector<DashboardTelemetrySample> dashboardMini;
    std::vector<double> gpuFrameTime;
    std::vector<MountedVolume> volumes;
  };

  static ReferenceFixtureData& ReferenceFixture() {
    static ReferenceFixtureData fixture = [] {
      constexpr std::uint64_t kGiB = 1024ull * 1024ull * 1024ull;
      ReferenceFixtureData f;
      Snapshot& s = f.snapshot;
      s.cpuPct = 37.0;
      s.cpuSampleValid = true;
      s.cpuCoreTempC = 58.0;
      s.estimatedFrequencyMhz = 4820.0;
      strcpy_s(s.cpuBrand, "AMD Ryzen 5 7000");
      s.gpuPct = 42.0;
      s.gpuPctValid = 1;
      s.gpuModel = L"RTX 5060 Ti";
      s.gpuTempC = 61.0;
      s.gpuVramTotalBytes = 16ull * kGiB;
      s.gpuVramUsedBytes = static_cast<std::uint64_t>(8.16 * static_cast<double>(kGiB));
      s.ramTotalBytes = 32ull * kGiB;
      s.ramUsedBytes = static_cast<std::uint64_t>(0.368 * static_cast<double>(s.ramTotalBytes));
      s.ramSampleValid = true;
      s.networkSampleValid = true;
      s.netDownBytesPerSec = 42'800'000ull;
      s.netUpBytesPerSec = 8'300'000ull;
      s.threadCount = 12;
      s.displayWidth = 1920;
      s.displayHeight = 1080;
      s.gpuDriverVersion = L"551.23";
      s.diskSampleValid = true;
      s.diskTotalBytes = 476ull * kGiB;
      s.diskFreeBytes = 245ull * kGiB;
      s.diskPctUsed = 48.0;
      s.selfSignatureValid = 1;
      s.selfHashComputed = 1;
      s.processSampleValid = true;
      s.processes = {
        { L"chrome.exe", 18472, 0, 0, 12.4, static_cast<std::uint64_t>(1.8 * kGiB), 2.0, 0, L"RUNNING" },
        { L"Monix.exe", 8216, 0, 0, 4.2, 420ull * 1024ull * 1024ull, 8.0, 0, L"RUNNING" },
        { L"explorer.exe", 4920, 0, 0, 1.8, 210ull * 1024ull * 1024ull, 0.0, 0, L"RUNNING" },
        { L"Spotify.exe", 15332, 0, 0, 2.1, 320ull * 1024ull * 1024ull, 1.0, 0, L"RUNNING" },
        { L"Discord.exe", 11156, 0, 0, 3.7, 280ull * 1024ull * 1024ull, 2.0, 0, L"RUNNING" }
      };

      f.counters.info = 1200;
      f.counters.debug = 639;
      f.counters.warnings = 3;
      const auto addLog = [](std::vector<LogEntry>& target, const wchar_t* time,
                             const wchar_t* severity, const wchar_t* module,
                             const wchar_t* domain, const wchar_t* message) {
        LogEntry entry;
        entry.time = time;
        entry.severity = severity;
        entry.module = module;
        entry.domain = domain;
        entry.message = message;
        target.push_back(std::move(entry));
      };
      addLog(f.events, L"22:59:38", L"INFO", L"ProcessMonitor", L"PROCESS",
        L"Process 'chrome.exe' (PID: 18472) started successfully.");
      addLog(f.events, L"22:59:38", L"INFO", L"MemoryManager", L"MEMORY",
        L"Allocated 84 MB to process 'chrome.exe' (PID: 18472).");
      addLog(f.events, L"22:59:39", L"DEBUG", L"GPUQueue", L"GPU",
        L"Command buffer submitted to graphics queue (ID: 0x7f2a).");
      addLog(f.events, L"22:59:40", L"WARN", L"NetworkMonitor", L"NETWORK",
        L"Latency 128ms is above threshold (100ms).");
      addLog(f.events, L"22:59:40", L"INFO", L"ShaderCache", L"SHADER",
        L"Pipeline 'crt-lottes-with-bezel.slangp' cache hit (98.7%).");
      addLog(f.events, L"22:59:41", L"INFO", L"Telemetry", L"SYSTEM",
        L"System telemetry data updated successfully.");
      addLog(f.events, L"22:59:41", L"DEBUG", L"TaskManager", L"TASKS",
        L"2 processes updated. Total: 128 active.");
      addLog(f.events, L"22:59:41", L"INFO", L"SecurityMonitor", L"SECURITY",
        L"Heuristic scan completed.");
      addLog(f.events, L"22:59:42", L"WARN", L"DiskMonitor", L"DISK",
        L"Drive D:\\ usage is above 85% (812 GB / 931 GB).");
      addLog(f.events, L"22:59:43", L"INFO", L"NetworkMonitor", L"NETWORK",
        L"Network connection established.");
      addLog(f.events, L"22:59:43", L"DEBUG", L"GPUQueue", L"GPU",
        L"GPU frame time: 3.82 ms.");
      addLog(f.events, L"22:59:44", L"INFO", L"System", L"SYSTEM",
        L"Backup completed.");

      addLog(f.logs, L"22:59:38.421", L"INFO", L"ProcessMonitor", L"PROCESS",
        L"Process 'chrome.exe' (PID: 18472) started successfully.");
      addLog(f.logs, L"22:59:38.742", L"INFO", L"MemoryManager", L"MEMORY",
        L"Allocated 84 MB to process 'chrome.exe' (PID: 18472).");
      addLog(f.logs, L"22:59:39.105", L"DEBUG", L"GPUQueue", L"GPU",
        L"Command buffer submitted to graphics queue (ID: 0x7f2a).");
      addLog(f.logs, L"22:59:40.225", L"WARN", L"NetworkMonitor", L"NETWORK",
        L"Latency 128ms is above threshold (100ms).");
      addLog(f.logs, L"22:59:40.982", L"INFO", L"ShaderCache", L"SHADER",
        L"Pipeline 'crt-lottes-with-bezel.slangp' cache hit (98.7%).");
      addLog(f.logs, L"22:59:41.337", L"INFO", L"Telemetry", L"SYSTEM",
        L"System telemetry data updated successfully.");
      addLog(f.logs, L"22:59:41.884", L"DEBUG", L"TaskManager", L"TASKS",
        L"2 processes updated. Total: 128 active.");
      addLog(f.logs, L"22:59:42.201", L"WARN", L"DiskMonitor", L"DISK",
        L"Drive D:\\ usage is above 85% (812 GB / 931 GB).");

      f.volumes = {
        { L"C:\\", static_cast<std::uint64_t>(230.6 * static_cast<double>(kGiB)), 476ull * kGiB },
        { L"D:\\", static_cast<std::uint64_t>(812.3 * kGiB), 931ull * kGiB },
        { L"E:\\", 98ull * kGiB, 465ull * kGiB }
      };

      constexpr std::array<double, 30> cpuPattern {
        54, 56, 55, 57, 54, 52, 54, 55, 56, 58, 55, 57, 54, 53, 55,
        56, 54, 57, 55, 54, 52, 53, 73, 61, 57, 55, 53, 56, 54, 52
      };
      constexpr std::array<double, 30> gpuPattern {
        42, 43, 44, 42, 41, 43, 44, 42, 45, 43, 42, 44, 43, 41, 42,
        44, 43, 46, 43, 42, 44, 43, 45, 42, 43, 44, 42, 43, 41, 42
      };
      constexpr std::array<double, 30> ramPattern {
        36, 37, 36, 38, 37, 36, 37, 38, 37, 36, 37, 39, 37, 36, 37,
        38, 36, 37, 38, 37, 36, 37, 38, 36, 37, 38, 36, 37, 38, 36
      };
      constexpr std::array<double, 30> vramPattern {
        50, 51, 50, 51, 52, 50, 51, 50, 52, 51, 50, 51, 50, 52, 51,
        50, 51, 53, 51, 50, 52, 51, 50, 51, 52, 50, 51, 52, 50, 51
      };
      const ULONGLONG now = GetTickCount64();
      const ULONGLONG firstSample = now > 59000 ? now - 59000 : 0;
      f.dashboard.reserve(60);
      f.dashboardMini.reserve(60);
      f.gpuFrameTime.reserve(60);
      constexpr std::array<double, 30> cpuMiniBars {
        18, 34, 72, 41, 57, 29, 83, 46, 65, 23, 54, 37, 78, 32, 61,
        44, 88, 28, 52, 39, 70, 25, 58, 43, 81, 33, 63, 21, 49, 74
      };
      constexpr std::array<double, 30> gpuMiniBars {
        18, 29, 46, 25, 63, 34, 54, 22, 39, 16, 49, 70, 27, 43, 31,
        61, 36, 52, 19, 42, 28, 76, 23, 47, 33, 57, 21, 40, 67, 30
      };
      constexpr std::array<double, 5> downPattern { 15.0, 35.0, 62.0, 43.0, 18.0 };
      constexpr std::array<double, 12> trafficVariation {
        0.85, 1.05, 0.92, 1.12, 0.80, 1.18, 0.96, 1.08, 0.88, 1.15, 0.91, 1.02
      };
      constexpr std::array<double, 60> framePattern {
        3.5, 4.1, 3.8, 5.3, 3.4, 4.5, 3.7, 3.2, 6.1, 3.8,
        4.2, 3.5, 7.4, 3.7, 4.6, 3.3, 11.6, 4.0, 3.6, 5.2,
        3.4, 4.3, 3.2, 8.8, 3.9, 4.6, 3.5, 3.1, 5.7, 3.8,
        4.0, 3.3, 6.5, 3.6, 4.7, 3.2, 10.4, 4.1, 3.5, 5.8,
        3.4, 4.4, 3.0, 8.1, 3.8, 4.5, 3.2, 3.7, 6.2, 3.5,
        4.3, 3.1, 9.3, 3.7, 4.8, 3.4, 3.2, 5.4, 3.9, 3.3
      };
      for (int i = 0; i < 60; ++i) {
        const int pattern = i % 30;
        DashboardTelemetrySample sample;
        sample.timestampMs = firstSample + static_cast<ULONGLONG>(i) * 1000;
        sample.cpuPct = i == 59 ? 37.0 : cpuPattern[static_cast<std::size_t>(pattern)];
        sample.gpuPct = i == 59 ? 42.0 : gpuPattern[static_cast<std::size_t>(pattern)];
        sample.ramPct = i == 59 ? 36.8 : ramPattern[static_cast<std::size_t>(pattern)];
        sample.vramPct = i == 59 ? 51.0 : vramPattern[static_cast<std::size_t>(pattern)];
        constexpr std::array<double, 10> upPattern {
          3.0, 7.0, 12.0, 5.0, 9.0, 14.0, 4.0, 10.0, 6.0, 8.0
        };
        sample.netDownMBps = downPattern[static_cast<std::size_t>(i % downPattern.size())] *
          trafficVariation[static_cast<std::size_t>(i / 5)];
        sample.netUpMBps = upPattern[static_cast<std::size_t>(i % upPattern.size())];
        sample.cpuValid = sample.gpuValid = sample.ramValid = sample.vramValid = sample.networkValid = true;
        f.dashboard.push_back(sample);
        DashboardTelemetrySample miniSample = sample;
        miniSample.cpuPct = i == 59 ? 37.0 : cpuMiniBars[static_cast<std::size_t>(pattern)];
        miniSample.gpuPct = i == 59 ? 42.0 : gpuMiniBars[static_cast<std::size_t>(pattern)];
        f.dashboardMini.push_back(miniSample);
        const double frame = i == 59 ? 3.82 : framePattern[static_cast<std::size_t>(i)];
        f.gpuFrameTime.push_back(frame);
      }
      return f;
    }();
    return fixture;
  }

  static CoreMonitorThemeContext MakeReferenceContext(const std::filesystem::path& rootDir) {
    ReferenceFixtureData& fixture = ReferenceFixture();
    CoreMonitorThemeContext ctx;
    ctx.snapshot = &fixture.snapshot;
    ctx.logs = &fixture.logs;
    ctx.dashboardEvents = &fixture.events;
    ctx.counters = &fixture.counters;
    ctx.dashboardHistory = &fixture.dashboard;
    ctx.dashboardMiniHistory = &fixture.dashboardMini;
    ctx.gpuFrameTimeHistory = &fixture.gpuFrameTime;
    ctx.config.themeMode = kCoreMonitorThemeMode;
    ctx.rootDir = rootDir;
    ctx.appUptimeSeconds = 4ull * 3600ull + 17ull * 60ull + 32ull;
    ctx.gpuFrameTimeMs = 3.82;
    ctx.gpuFrameTimeValid = true;
    ctx.visualReferenceMode = true;
    ctx.rendererName = L"VULKAN 1.3";
    ctx.shaderName = L"crt-lottes-with-bezel";
    ctx.fontName = L"Perfect DOS VGA 437 Win";
    ctx.menuIndex = 0;
    ctx.activeFilter = 0;
    return ctx;
  }

  static void DrawReferenceDashboard(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    const Snapshot& s = SnapshotOrDefault(ctx);
    DrawHeader(dc, c, ctx);
    RefDrawSidebar(dc, c, ctx);

    RefPanel(dc, c, 289, 82, 773, 38);
    RefText(dc, c, 311, 87, 728, 28, L"SYSTEM OVERVIEW", RefHeadingFont(ctx), kRefGreen, DT_CENTER);

    const bool cpuValid = s.cpuSampleValid;
    const bool ramValid = s.ramSampleValid && s.ramTotalBytes > 0;
    const bool gpuValid = s.gpuPctValid == 1;
    const double cpu = cpuValid ? std::clamp(s.cpuPct, 0.0, 100.0) : 0.0;
    const double ram = ramValid ? std::clamp(BytesToGb(s.ramUsedBytes) * 100.0 / BytesToGb(s.ramTotalBytes), 0.0, 100.0) : 0.0;
    const double gpu = gpuValid ? std::clamp(s.gpuPct, 0.0, 100.0) : 0.0;
    const double ramUsed = ramValid ? BytesToGb(s.ramUsedBytes) : 0.0;
    const double ramTotal = ramValid ? BytesToGb(s.ramTotalBytes) : 0.0;
    const double vramUsed = BytesToGb(s.gpuVramUsedBytes);
    RefDrawMetricCard(dc, c, ctx, 298, 169, L"CPU", cpuValid ? Fixed(cpu, 0) + L"%" : L"N/A",
      s.estimatedFrequencyMhz > 0 ? Fixed(s.estimatedFrequencyMhz / 1000.0, 2) + L" GHz" : L"N/A",
      s.cpuCoreTempC > 0 ? Fixed(s.cpuCoreTempC, 0) + L"\x00B0" L"C" : L"N/A", ctx.cpuHistory, cpu, false,
      cpu >= 85.0 ? kRefBright : kRefGreen);
    RefDrawMetricCard(dc, c, ctx, 478, 188, L"MEMORY", ramValid ? Fixed(ramUsed, 1) + L" GB" : L"N/A",
      ramValid ? L"/ " + Fixed(ramTotal, 0) + L" GB" : L"TOTAL N/A", ramValid ? Fixed(ram, 1) + L"%" : L"N/A",
      ctx.ramHistory, ram, true);
    RefDrawMetricCard(dc, c, ctx, 678, 177, L"GPU", gpuValid ? Fixed(gpu, 0) + L"%" : L"N/A",
      s.gpuTempC > 0 ? Fixed(s.gpuTempC, 0) + L"\x00B0" L"C" : L"N/A",
      s.gpuVramTotalBytes > 0 ? Fixed(vramUsed, 1) + L" GB VRAM" : L"VRAM N/A",
      ctx.gpuHistory, gpu, false);
    RefDrawNetworkCard(dc, c, ctx, s);

    RefDrawPerformance(dc, c, ctx, s);
    RefDrawProcesses(dc, c, ctx);
    RefDrawFrameTime(dc, c, ctx);
    RefDrawMemory(dc, c, s, ctx);
    RefDrawEvents(dc, c, ctx);
    RefDrawStatus(dc, c, s, ctx);
    RefDrawDisks(dc, c, ctx, s);
    RefDrawLogs(dc, c, ctx);
    RefDrawFooter(dc, c, ctx);
  }
