#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <shlobj.h>
#include <winioctl.h>

#include <cstdint>
#include <string>
#include <vector>

#include "FilesystemCollector.hpp"

#ifndef FSCTL_IS_VOLUME_DIRTY
#define FSCTL_IS_VOLUME_DIRTY CTL_CODE(FILE_DEVICE_FILE_SYSTEM, 30, METHOD_BUFFERED, FILE_ANY_ACCESS)
#endif

namespace monix {

void ScanDirectory(const wchar_t* path, int& totalFiles, int& hiddenFiles, int& systemFiles, int& reparsePoints, int& sparseFiles) {
  totalFiles = 0;
  hiddenFiles = 0;
  systemFiles = 0;
  reparsePoints = 0;
  sparseFiles = 0;
  WIN32_FIND_DATAW fd = {};
  std::wstring searchPath = std::wstring(path) + L"\\*";
  HANDLE hFind = FindFirstFileW(searchPath.c_str(), &fd);
  if (hFind == INVALID_HANDLE_VALUE) return;
  do {
    if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
    totalFiles++;
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) hiddenFiles++;
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM) systemFiles++;
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) reparsePoints++;
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_SPARSE_FILE) sparseFiles++;
  } while (FindNextFileW(hFind, &fd));
  FindClose(hFind);
}

int CountAlternateDataStreams(const wchar_t* filePath) {
  int adsCount = 0;
  WIN32_FIND_STREAM_DATA streamData = {};
  HANDLE hStream = FindFirstStreamW(filePath, FindStreamInfoStandard, &streamData, 0);
  if (hStream != INVALID_HANDLE_VALUE) {
    do {
      // Every stream name starts with ':'. Skip the unnamed default stream
      // (":$DATA" / "::$DATA") so only real named streams are counted.
      if (wcscmp(streamData.cStreamName, L":$DATA") != 0 &&
          wcscmp(streamData.cStreamName, L"::$DATA") != 0) {
        adsCount++;
      }
    } while (FindNextStreamW(hStream, &streamData));
    FindClose(hStream);
  }
  return adsCount;
}

void CollectFilesystemData(Snapshot& snapshot) {
  snapshot.fsSystem32FileCount = 0;
  snapshot.fsSystem32HiddenCount = 0;
  snapshot.fsSystem32SystemCount = 0;
  snapshot.fsDriversFileCount = 0;
  snapshot.fsDriversHiddenCount = 0;
  snapshot.fsRecycleBinContentCount = 0;
  snapshot.fsProgramFilesCount = 0;
  snapshot.fsVolumeDirtyBit = 0;
  snapshot.fsVolumeLabel.clear();
  snapshot.fsVolumeSerial = 0;
  snapshot.fsMountPointCount = 0;
  snapshot.fsReparsePointCount = 0;
  snapshot.fsSparseFileCount = 0;
  snapshot.fsAdsWithDataCount = 0;
  snapshot.fsIntegrityFailures = 0;
  snapshot.fsUsnJournalId = 0;
  snapshot.fsLastUsn = 0;
  snapshot.fsCorruptionWarnings = 0;
  snapshot.fsChkdskPending = 0;

  wchar_t winDir[MAX_PATH] = {};
  GetWindowsDirectoryW(winDir, MAX_PATH);
  std::wstring sys32 = std::wstring(winDir) + L"\\System32";
  std::wstring drivers = std::wstring(winDir) + L"\\System32\\drivers";
  std::wstring recycle = L"";

  wchar_t recycleBinPath[MAX_PATH] = {};
  if (SHGetFolderPathW(nullptr, CSIDL_BITBUCKET, nullptr, 0, recycleBinPath) == S_OK) {
    recycle = recycleBinPath;
  }

  ScanDirectory(sys32.c_str(), snapshot.fsSystem32FileCount, snapshot.fsSystem32HiddenCount, snapshot.fsSystem32SystemCount, snapshot.fsReparsePointCount, snapshot.fsSparseFileCount);
  int driversTotal = 0, driversHidden = 0, driversSys = 0, driversReparse = 0, driversSparse = 0;
  ScanDirectory(drivers.c_str(), driversTotal, driversHidden, driversSys, driversReparse, driversSparse);
  snapshot.fsDriversFileCount = driversTotal;
  snapshot.fsDriversHiddenCount = driversHidden;
  snapshot.fsReparsePointCount += driversReparse;
  snapshot.fsSparseFileCount += driversSparse;

  WIN32_FIND_DATAW fd = {};
  if (!recycle.empty()) {
    std::wstring recyclePath = recycle + L"\\*";
    HANDLE hFind = FindFirstFileW(recyclePath.c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
      do {
        if (wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0) {
          snapshot.fsRecycleBinContentCount++;
        }
      } while (FindNextFileW(hFind, &fd));
      FindClose(hFind);
    }
  }

  wchar_t progFiles[MAX_PATH] = {};
  if (GetEnvironmentVariableW(L"ProgramFiles", progFiles, MAX_PATH)) {
    int pfTotal = 0, pfHidden = 0, pfSys = 0, pfReparse = 0, pfSparse = 0;
    ScanDirectory(progFiles, pfTotal, pfHidden, pfSys, pfReparse, pfSparse);
    snapshot.fsProgramFilesCount = pfTotal;
    snapshot.fsReparsePointCount += pfReparse;
    snapshot.fsSparseFileCount += pfSparse;
  }

  wchar_t volRoot[] = {L'C', L':', L'\\', 0};
  wchar_t volLabel[MAX_PATH + 1] = {};
  DWORD volSerial = 0;
  DWORD maxCompLen = 0;
  DWORD fsFlags = 0;
  if (GetVolumeInformationW(volRoot, volLabel, MAX_PATH + 1, &volSerial, &maxCompLen, &fsFlags, nullptr, 0)) {
    snapshot.fsVolumeLabel = volLabel;
    snapshot.fsVolumeSerial = volSerial;
    // FILE_CASE_PRESERVED_NAMES (0x2) has nothing to do with dirtiness and
    // is always set on NTFS, which reported every volume as chkdsk-pending.
    // Ask the filesystem directly instead.
    wchar_t volDevice[8] = L"\\\\.\\";
    volDevice[4] = volRoot[0];
    volDevice[5] = volRoot[1];
    HANDLE hVolDevice = CreateFileW(volDevice, 0,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, 0, nullptr);
    if (hVolDevice != INVALID_HANDLE_VALUE) {
      DWORD dirty = 0;
      DWORD returned = 0;
      if (DeviceIoControl(hVolDevice, FSCTL_IS_VOLUME_DIRTY, nullptr, 0,
              &dirty, sizeof(dirty), &returned, nullptr) &&
          returned == sizeof(dirty) && dirty != 0) {
        snapshot.fsVolumeDirtyBit = 1;
        snapshot.fsChkdskPending = 1;
      }
      CloseHandle(hVolDevice);
    }
  }

  std::vector<wchar_t> mountPoints(8192, L'\0');
  wchar_t volName[MAX_PATH + 1] = {};
  HANDLE hVol = FindFirstVolumeW(volName, MAX_PATH + 1);
  if (hVol != INVALID_HANDLE_VALUE) {
    do {
      DWORD mountCount = 0;
      if (GetVolumePathNamesForVolumeNameW(volName, mountPoints.data(), static_cast<DWORD>(mountPoints.size()), &mountCount)) {
        wchar_t* p = mountPoints.data();
        while (*p) {
          snapshot.fsMountPointCount++;
          p += wcslen(p) + 1;
        }
      }
    } while (FindNextVolumeW(hVol, volName, MAX_PATH + 1));
    FindVolumeClose(hVol);
  }

  wchar_t testPath[MAX_PATH] = {};
  wcscpy_s(testPath, winDir);
  wcscat_s(testPath, L"\\System32\\ntoskrnl.exe");
  snapshot.fsAdsWithDataCount = CountAlternateDataStreams(testPath);
}

}
