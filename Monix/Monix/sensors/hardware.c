#include <stdint.h>
#include "sensors.h"

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <psapi.h>
#include <powrprof.h>
#include <powerbase.h>
#include <iphlpapi.h>
#include <pdh.h>
#include <winreg.h>
#include <netioapi.h>
#include <math.h>
#include <pdhmsg.h>
#include <tlhelp32.h>
#include <intrin.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

/* PROCESSOR_POWER_INFORMATION is not declared anywhere in SDK 10.0.26100
   headers (CallNtPowerInformation lives in powerbase.h). Same layout as
   the documented structure; local name avoids clashing with older SDKs
   that do declare it in powrprof.h. */
typedef struct MonixProcessorPowerInfo {
    ULONG number;
    ULONG maxMhz;
    ULONG currentMhz;
    ULONG mhzLimit;
    ULONG maxIdleState;
    ULONG currentIdleState;
} MonixProcessorPowerInfo;

#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "powrprof.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "pdh.lib")
#pragma comment(lib, "ws2_32.lib")

static void copy_wide_to_ansi(char* dst, size_t dstSize, const wchar_t* src)
{
    if (!dst || dstSize == 0) return;
    dst[0] = '\0';
    if (!src || !src[0]) return;
    WideCharToMultiByte(CP_UTF8, 0, src, -1, dst, (int)dstSize, NULL, NULL);
    dst[dstSize - 1] = '\0';
}

static uint64_t filetime_to_u64(const FILETIME* ft)
{
    return ((uint64_t)ft->dwHighDateTime << 32) | ft->dwLowDateTime;
}

/* ============================================================
   RAM
   ============================================================ */

void hw_read_ram(RamInfo* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));

    MEMORYSTATUSEX mem = {0};
    mem.dwLength = sizeof(mem);
    if (!GlobalMemoryStatusEx(&mem)) return;

    out->totalBytes = mem.ullTotalPhys;
    out->availableBytes = mem.ullAvailPhys;
    out->usedBytes = mem.ullTotalPhys >= mem.ullAvailPhys
        ? mem.ullTotalPhys - mem.ullAvailPhys : 0;
    out->loadPercent = mem.dwMemoryLoad;
    out->speedValid = 0;
    out->topologyValid = 0;
}

/* ============================================================
   CPU TIMES
   ============================================================ */

void hw_read_cpu_times(CpuTimes* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));

    FILETIME idle, kernel, user;
    if (!GetSystemTimes(&idle, &kernel, &user)) return;

    out->idleTime = filetime_to_u64(&idle);
    out->kernelTime = filetime_to_u64(&kernel);
    out->userTime = filetime_to_u64(&user);
}

/* ============================================================
   UPTIME
   ============================================================ */

uint64_t hw_get_uptime_ms(void)
{
    return GetTickCount64();
}

/* ============================================================
   CPU METADATA
   ============================================================ */

static void read_processor_topology(CpuMeta* out)
{
    DWORD len = 0;
    if (GetLogicalProcessorInformationEx(RelationProcessorCore, NULL, &len) ||
        GetLastError() != ERROR_INSUFFICIENT_BUFFER) {
        return;
    }

    SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX* buf =
        (SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*)HeapAlloc(GetProcessHeap(), 0, len);
    if (!buf) return;

    uint32_t cores = 0;
    uint32_t logical = 0;

    if (GetLogicalProcessorInformationEx(RelationProcessorCore, buf, &len)) {
        DWORD off = 0;
        while (off < len) {
            SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX* e =
                (SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*)((BYTE*)buf + off);
            if (e->Relationship == RelationProcessorCore) {
                ++cores;
                for (WORD g = 0; g < e->Processor.GroupCount; ++g) {
                    logical += (uint32_t)__popcnt64(e->Processor.GroupMask[g].Mask);
                }
            }
            if (e->Size == 0) break;
            off += e->Size;
        }
    }

    HeapFree(GetProcessHeap(), 0, buf);

    uint32_t packages = 0;
    len = 0;
    if (GetLogicalProcessorInformationEx(RelationProcessorPackage, NULL, &len) ||
        GetLastError() != ERROR_INSUFFICIENT_BUFFER) {
        packages = 1;
    } else {
        buf = (SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*)HeapAlloc(GetProcessHeap(), 0, len);
        if (buf) {
            if (GetLogicalProcessorInformationEx(RelationProcessorPackage, buf, &len)) {
                DWORD off = 0;
                while (off < len) {
                    SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX* e =
                        (SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*)((BYTE*)buf + off);
                    if (e->Relationship == RelationProcessorPackage) ++packages;
                    if (e->Size == 0) break;
                    off += e->Size;
                }
            }
            HeapFree(GetProcessHeap(), 0, buf);
        }
    }

    if (logical) out->logicalCpus = logical;
    if (packages == 0) packages = 1;

    out->packageCount = packages;
    out->coreCountPerPackage = cores ? (cores / packages) : 0;
}

void hw_read_cpu_meta(CpuMeta* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));

    CpuInfo cpu = {0};
    cpu_identify(&cpu);

    out->family = cpu.family;
    out->model = cpu.model;
    out->stepping = cpu.stepping;
    out->featuresEdx = cpu.featuresEdx;
    out->featuresEcx = cpu.featuresEcx;
    out->extFeatures = cpu.extFeatures;

    SYSTEM_INFO sys = {0};
    GetNativeSystemInfo(&sys);
    out->logicalCpus = sys.dwNumberOfProcessors;
    out->htEnabled = (cpu.featuresEdx & (1u << 28)) ? 1u : 0u;

    uint32_t eax = 0, ebx = 0, ecx = 0, edx = 0;
    cpu_cpuid(0, 0, &eax, &ebx, &ecx, &edx);
    out->maxLeaf = eax;

    cpu_cpuid(0x80000000u, 0, &eax, &ebx, &ecx, &edx);
    out->maxExtLeaf = eax;

    read_processor_topology(out);

    if (out->logicalCpus == 0) out->logicalCpus = sys.dwNumberOfProcessors;
    if (out->coreCountPerPackage == 0) out->coreCountPerPackage = cpu.physicalCores;
    if (out->packageCount == 0) out->packageCount = 1;
}

/* ============================================================
   CPU CLOCK
   ============================================================ */

void hw_estimate_base_clock(CpuMeta* meta)
{
    if (!meta) return;

    LARGE_INTEGER freq = {0};
    LARGE_INTEGER start = {0};
    LARGE_INTEGER end = {0};
    if (!QueryPerformanceFrequency(&freq) || freq.QuadPart <= 0) return;

    uint64_t tscStart = cpu_read_tsc();
    QueryPerformanceCounter(&start);
    Sleep(50);
    QueryPerformanceCounter(&end);
    uint64_t tscEnd = cpu_read_tsc();

    const double seconds =
        (double)(end.QuadPart - start.QuadPart) / (double)freq.QuadPart;

    if (seconds > 0.0 && tscEnd > tscStart) {
        meta->tscPerSec = (uint64_t)((double)(tscEnd - tscStart) / seconds);
        meta->invariantTsc = meta->tscPerSec;
        meta->nominalFrequencyHz = meta->tscPerSec;
    }

    DWORD processorCount = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    DWORD len = sizeof(MonixProcessorPowerInfo) * processorCount;
    if (processorCount && len / sizeof(MonixProcessorPowerInfo) == processorCount) {
        MonixProcessorPowerInfo* p =
            (MonixProcessorPowerInfo*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, len);
        if (p) {
            if (CallNtPowerInformation(ProcessorInformation, NULL, 0, p, len) == 0) {
                DWORD count = len / sizeof(MonixProcessorPowerInfo);
                DWORD maxMhz = 0;
                DWORD currentMhz = 0;
                for (DWORD i = 0; i < count; ++i) {
                    if (p[i].maxMhz > maxMhz) maxMhz = p[i].maxMhz;
                    if (p[i].currentMhz > currentMhz) currentMhz = p[i].currentMhz;
                }
                if (maxMhz) meta->maxFrequencyHz = (uint64_t)maxMhz * 1000000ULL;
                if (currentMhz && !meta->nominalFrequencyHz)
                    meta->nominalFrequencyHz = (uint64_t)currentMhz * 1000000ULL;
            }
            HeapFree(GetProcessHeap(), 0, p);
        }
    }
}

/* ============================================================
   MEMORY INFO
   ============================================================ */

void hw_read_memory_info(MemoryInfo* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));

    PERFORMANCE_INFORMATION info = {0};
    info.cb = sizeof(info);
    if (GetPerformanceInfo(&info, sizeof(info))) {
        out->commitUsedBytes = (uint64_t)info.CommitTotal * info.PageSize;
        out->commitLimitBytes = (uint64_t)info.CommitLimit * info.PageSize;
        out->commitPeakBytes = (uint64_t)info.CommitPeak * info.PageSize;
        out->kernelPagedBytes = (uint64_t)info.KernelPaged * info.PageSize;
        out->kernelNonPagedBytes = (uint64_t)info.KernelNonpaged * info.PageSize;
        out->systemCacheBytes = (uint64_t)info.SystemCache * info.PageSize;
        out->workingSetTotal = 0; /* PERFORMANCE_INFORMATION has no system working-set total. */
    }

    MEMORYSTATUSEX mem = {0};
    mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem)) {
        out->availablePhysicalBytes = mem.ullAvailPhys;
        out->pagefileLimitBytes = mem.ullTotalPageFile;
        out->pagefileUsedBytes = mem.ullTotalPageFile >= mem.ullAvailPageFile
            ? mem.ullTotalPageFile - mem.ullAvailPageFile : 0;
        if (mem.ullTotalPageFile)
            out->pagefilePctUsed =
                ((double)out->pagefileUsedBytes / (double)mem.ullTotalPageFile) * 100.0;
    }

    if (out->commitLimitBytes) {
        out->commitPressurePct =
            ((double)out->commitUsedBytes / (double)out->commitLimitBytes) * 100.0;
    }
}

/* ============================================================
   STORAGE
   ============================================================ */

void hw_read_storage_info(StorageInfo* out)
{
    /* PDH disk counters. Opened on first call and collected per poll:
       ops/queue/latency are otherwise never set, which left snapshot
       IOPS at 0 (and the helper's load percentages were not IOPS). */
    static PDH_HQUERY g_diskQuery = NULL;
    static PDH_HCOUNTER g_diskReadOps = NULL;
    static PDH_HCOUNTER g_diskWriteOps = NULL;
    static PDH_HCOUNTER g_diskQueue = NULL;
    static PDH_HCOUNTER g_diskReadLat = NULL;
    static PDH_HCOUNTER g_diskWriteLat = NULL;
    static int g_diskPdhOpen = 0;

    if (!out) return;
    memset(out, 0, sizeof(*out));

    out->health.smartHealthOk = -1;
    out->validFlags = 1u;
    out->health.temperatureValid = 0;
    out->performance.diskQueueLength = -1.0;
    out->performance.readLatencyMs = -1.0;
    out->performance.writeLatencyMs = -1.0;

    if (!g_diskPdhOpen) {
        if (PdhOpenQueryW(NULL, 0, &g_diskQuery) == ERROR_SUCCESS) {
            int coreCounters = 0;
            if (PdhAddEnglishCounterW(g_diskQuery, L"\\PhysicalDisk(_Total)\\Disk Reads/sec", 0, &g_diskReadOps) == ERROR_SUCCESS) coreCounters++;
            if (PdhAddEnglishCounterW(g_diskQuery, L"\\PhysicalDisk(_Total)\\Disk Writes/sec", 0, &g_diskWriteOps) == ERROR_SUCCESS) coreCounters++;
            if (PdhAddEnglishCounterW(g_diskQuery, L"\\PhysicalDisk(_Total)\\Current Disk Queue Length", 0, &g_diskQueue) == ERROR_SUCCESS) coreCounters++;
            // Optional: latency counters use the "Avg. Disk ..." names.
            PdhAddEnglishCounterW(g_diskQuery, L"\\PhysicalDisk(_Total)\\Avg. Disk Read sec/Transfer", 0, &g_diskReadLat);
            PdhAddEnglishCounterW(g_diskQuery, L"\\PhysicalDisk(_Total)\\Avg. Disk Write sec/Transfer", 0, &g_diskWriteLat);
            if (coreCounters == 3) {
                g_diskPdhOpen = 1;
            } else {
                PdhCloseQuery(g_diskQuery);
                g_diskQuery = NULL;
                g_diskReadOps = g_diskWriteOps = g_diskQueue = NULL;
                g_diskReadLat = g_diskWriteLat = NULL;
            }
        }
    }
    if (g_diskPdhOpen && PdhCollectQueryData(g_diskQuery) == ERROR_SUCCESS) {
        PDH_FMT_COUNTERVALUE v;
        if (g_diskReadOps && PdhGetFormattedCounterValue(g_diskReadOps, PDH_FMT_DOUBLE, NULL, &v) == ERROR_SUCCESS &&
            v.CStatus == (DWORD)PDH_CSTATUS_VALID_DATA && v.doubleValue >= 0.0) {
            out->performance.readOpsPerSec = (uint64_t)(v.doubleValue + 0.5);
        }
        if (g_diskWriteOps && PdhGetFormattedCounterValue(g_diskWriteOps, PDH_FMT_DOUBLE, NULL, &v) == ERROR_SUCCESS &&
            v.CStatus == (DWORD)PDH_CSTATUS_VALID_DATA && v.doubleValue >= 0.0) {
            out->performance.writeOpsPerSec = (uint64_t)(v.doubleValue + 0.5);
        }
        if (g_diskQueue && PdhGetFormattedCounterValue(g_diskQueue, PDH_FMT_DOUBLE, NULL, &v) == ERROR_SUCCESS &&
            v.CStatus == (DWORD)PDH_CSTATUS_VALID_DATA && v.doubleValue >= 0.0) {
            out->performance.diskQueueLength = v.doubleValue;
        }
        if (g_diskReadLat && PdhGetFormattedCounterValue(g_diskReadLat, PDH_FMT_DOUBLE, NULL, &v) == ERROR_SUCCESS &&
            v.CStatus == (DWORD)PDH_CSTATUS_VALID_DATA && v.doubleValue >= 0.0) {
            out->performance.readLatencyMs = v.doubleValue * 1000.0;
        }
        if (g_diskWriteLat && PdhGetFormattedCounterValue(g_diskWriteLat, PDH_FMT_DOUBLE, NULL, &v) == ERROR_SUCCESS &&
            v.CStatus == (DWORD)PDH_CSTATUS_VALID_DATA && v.doubleValue >= 0.0) {
            out->performance.writeLatencyMs = v.doubleValue * 1000.0;
        }
    }

    wchar_t root[4] = L"C:\\";
    wchar_t winDir[MAX_PATH] = {0};
    if (GetWindowsDirectoryW(winDir, MAX_PATH) >= 2 &&
        winDir[1] == L':') {
        root[0] = winDir[0];
        root[1] = L':';
    }

    ULARGE_INTEGER freeBytes = {0};
    ULARGE_INTEGER totalBytes = {0};
    ULARGE_INTEGER availableBytes = {0};

    if (GetDiskFreeSpaceExW(root, &availableBytes, &totalBytes, &freeBytes)) {
        out->usage.totalBytes = totalBytes.QuadPart;
        out->usage.freeBytes = freeBytes.QuadPart;
        out->usage.usedBytes =
            totalBytes.QuadPart >= freeBytes.QuadPart
            ? totalBytes.QuadPart - freeBytes.QuadPart : 0;
        if (totalBytes.QuadPart) {
            out->usage.usedPercent =
                ((double)out->usage.usedBytes / (double)totalBytes.QuadPart) * 100.0;
        }
    }

    out->deviceCount = 1;
}

/* ============================================================
   GPU
   ============================================================ */

void hw_read_gpu_info(GpuInfo* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));

    DISPLAY_DEVICEA dev = {0};
    dev.cb = sizeof(dev);

    for (DWORD i = 0; EnumDisplayDevicesA(NULL, i, &dev, 0); ++i) {
        if (!(dev.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER)) {
            if (dev.DeviceString[0]) {
                strncpy_s(out->name, sizeof(out->name), dev.DeviceString, _TRUNCATE);
            } else {
                strncpy_s(out->name, sizeof(out->name), dev.DeviceName, _TRUNCATE);
            }
            break;
        }
        dev.cb = sizeof(dev);
    }

    /* Usage, temperature, VRAM and power are hardware/vendor-specific.
       Leave them at zero with explicit validity flags rather than inventing data. */
    out->gpuTempValid = 0;
    out->validFlags = out->name[0] ? 1u : 0u;
}

/* ============================================================
   SYSTEM
   ============================================================ */

void hw_read_system_info(SystemInfo* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));

    DWORD size = sizeof(out->computerName);
    GetComputerNameA(out->computerName, &size);

    size = sizeof(out->userName);
    GetUserNameA(out->userName, &size);

    strncpy_s(out->osName, sizeof(out->osName), "Windows", _TRUNCATE);

    HKEY key = NULL;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
        0, KEY_READ | KEY_WOW64_64KEY, &key) == ERROR_SUCCESS) {

        wchar_t value[128];
        DWORD type = 0, bytes = sizeof(value);
        if (RegQueryValueExW(key, L"CurrentBuildNumber", NULL, &type,
                             (BYTE*)value, &bytes) == ERROR_SUCCESS &&
            (type == REG_SZ || type == REG_EXPAND_SZ)) {
            copy_wide_to_ansi(out->osVersion, sizeof(out->osVersion), value);
            out->windowsBuild = (uint32_t)strtoul(out->osVersion, NULL, 10);
        }
        RegCloseKey(key);
    }

    SYSTEM_INFO sys = {0};
    GetNativeSystemInfo(&sys);
    out->architecture = (uint32_t)sys.wProcessorArchitecture;
    out->validFlags |= 1u;

    ULONGLONG uptime = GetTickCount64();
    out->uptimeDays = (uint32_t)(uptime / (24ULL * 60ULL * 60ULL * 1000ULL));

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32 pe = {0};
        pe.dwSize = sizeof(pe);
        if (Process32First(snap, &pe)) {
            do {
                out->processCount++;
                out->threadCount += pe.cntThreads;
            } while (Process32Next(snap, &pe));
        }
        CloseHandle(snap);
    }

    /* FILETIME is 100-ns intervals since 1601; uptime is milliseconds. */
    FILETIME nowFt;
    GetSystemTimeAsFileTime(&nowFt);
    const uint64_t now = filetime_to_u64(&nowFt);
    const uint64_t uptime100ns = uptime * 10000ULL;
    out->bootTime = now > uptime100ns ? now - uptime100ns : 0;
}

/* ============================================================
   MOTHERBOARD
   ============================================================ */

static void read_bios_string(HKEY key, const wchar_t* name, char* dst, size_t dstSize)
{
    wchar_t value[256] = {0};
    DWORD type = 0, bytes = sizeof(value);
    if (RegQueryValueExW(key, name, NULL, &type, (BYTE*)value, &bytes) == ERROR_SUCCESS &&
        (type == REG_SZ || type == REG_EXPAND_SZ)) {
        copy_wide_to_ansi(dst, dstSize, value);
    }
}

void hw_read_motherboard_info(MotherboardInfo* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));

    HKEY key = NULL;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
        L"HARDWARE\\DESCRIPTION\\System\\BIOS",
        0, KEY_READ, &key) != ERROR_SUCCESS) {
        return;
    }

    read_bios_string(key, L"BaseBoardManufacturer", out->manufacturer, sizeof(out->manufacturer));
    read_bios_string(key, L"BaseBoardProduct", out->product, sizeof(out->product));
    read_bios_string(key, L"BaseBoardVersion", out->version, sizeof(out->version));
    read_bios_string(key, L"BaseBoardSerialNumber", out->serial, sizeof(out->serial));
    read_bios_string(key, L"BIOSVersion", out->biosVersion, sizeof(out->biosVersion));
    read_bios_string(key, L"BIOSReleaseDate", out->biosDate, sizeof(out->biosDate));
    out->validFlags = 1u;

    RegCloseKey(key);
}

/* ============================================================
   BATTERY
   ============================================================ */

void hw_read_battery_info(BatteryInfo* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));

    SYSTEM_POWER_STATUS ps = {0};
    if (!GetSystemPowerStatus(&ps)) return;

    out->present = (ps.BatteryFlag != 128 && ps.BatteryFlag != 255) ? 1 : 0;
    out->charging = (ps.BatteryFlag & 8) ? 1 : 0;

    if (ps.BatteryLifePercent != 255)
        out->levelPercent = (int)ps.BatteryLifePercent;
    out->validFlags = out->present ? 1u : 0u;
}


/* ============================================================
   CPU TIMING / DELTAS
   ============================================================ */

void hw_read_cpu_tsc(CpuTscResult* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (cpu_supports_rdtscp()) {
        out->tsc = cpu_read_tscp(&out->aux);
        out->coreId = out->aux;
        out->flags = 1u;
    } else {
        out->tsc = cpu_read_tsc();
        out->flags = 0u;
    }
}

void hw_read_cpu_times_delta(
    const CpuTimes* previous,
    const CpuTimes* current,
    CpuTimesDelta* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!previous || !current) return;

    out->kernelTicks = current->kernelTime >= previous->kernelTime
        ? current->kernelTime - previous->kernelTime : 0;
    out->userTicks = current->userTime >= previous->userTime
        ? current->userTime - previous->userTime : 0;
    out->idleTicks = current->idleTime >= previous->idleTime
        ? current->idleTime - previous->idleTime : 0;

    out->totalTicks = out->kernelTicks + out->userTicks;
    /* GetSystemTimes reports kernelTime inclusive of idleTime. */
    if (out->idleTicks > out->kernelTicks)
        out->idleTicks = out->kernelTicks;
}

/* ============================================================
   NETWORK
   ============================================================ */

void hw_read_network_stats(NetStats* out)
{
    static uint64_t prevIn = 0, prevOut = 0;
    static uint64_t prevPkIn = 0, prevPkOut = 0;
    static ULONGLONG prevTick = 0;

    if (!out) return;
    memset(out, 0, sizeof(*out));

    PMIB_IF_TABLE2 table = NULL;
    if (GetIfTable2(&table) != NO_ERROR || !table) return;

    out->interfaceCount = table->NumEntries;
    uint64_t totalIn = 0, totalOut = 0, totalPkIn = 0, totalPkOut = 0;

    for (ULONG i = 0; i < table->NumEntries; ++i) {
        const MIB_IF_ROW2* row = &table->Table[i];
        if (row->OperStatus != IfOperStatusUp) continue;
        totalIn += row->InOctets;
        totalOut += row->OutOctets;
        totalPkIn += row->InUcastPkts + row->InNUcastPkts;
        totalPkOut += row->OutUcastPkts + row->OutNUcastPkts;
        out->errorsIn += row->InErrors;
        out->errorsOut += row->OutErrors;
        out->droppedIn += row->InDiscards;
        out->droppedOut += row->OutDiscards;
    }

    const ULONGLONG now = GetTickCount64();
    if (prevTick != 0 && now > prevTick) {
        const double seconds = (double)(now - prevTick) / 1000.0;
        if (seconds > 0.0) {
            out->inBytesPerSec = (uint64_t)((totalIn >= prevIn ? totalIn - prevIn : 0) / seconds);
            out->outBytesPerSec = (uint64_t)((totalOut >= prevOut ? totalOut - prevOut : 0) / seconds);
            out->packetsInPerSec = (uint64_t)((totalPkIn >= prevPkIn ? totalPkIn - prevPkIn : 0) / seconds);
            out->packetsOutPerSec = (uint64_t)((totalPkOut >= prevPkOut ? totalPkOut - prevPkOut : 0) / seconds);
        }
    }
    prevIn = totalIn; prevOut = totalOut; prevPkIn = totalPkIn; prevPkOut = totalPkOut; prevTick = now;

    out->validFlags = 1u;
    FreeMibTable(table);
}

/* ============================================================
   TEMPERATURE
   ============================================================ */

void hw_read_temperature(Temperature* out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    strncpy_s(out->source, sizeof(out->source), "unavailable", _TRUNCATE);
    out->valid = 0;
    out->estimated = 0;
}

/* ============================================================
   EXTENDED MEMORY / PAGEFILE DATA
   ============================================================ */

/* The existing MemoryInfo intentionally uses documented Win32 APIs.
   Keep unsupported standby-list internals invalid rather than guessing. */
