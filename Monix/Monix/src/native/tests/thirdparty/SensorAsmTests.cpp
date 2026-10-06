#include <doctest/doctest.h>

#include "../../../../sensors/sensors.h"

#include <cstddef>
#include <cstring>
#include <intrin.h>

static_assert(sizeof(CpuInfo) == 164, "CpuInfo layout drifted: cpu.asm writes fixed offsets");
static_assert(offsetof(CpuInfo, family) == 64, "family offset drifted");
static_assert(offsetof(CpuInfo, model) == 68, "model offset drifted");
static_assert(offsetof(CpuInfo, stepping) == 72, "stepping offset drifted");
static_assert(offsetof(CpuInfo, physicalCores) == 76, "physicalCores offset drifted");
static_assert(offsetof(CpuInfo, logicalCores) == 80, "logicalCores offset drifted");
static_assert(offsetof(CpuInfo, featuresEdx) == 84, "featuresEdx offset drifted");
static_assert(offsetof(CpuInfo, featuresEcx) == 88, "featuresEcx offset drifted");
static_assert(offsetof(CpuInfo, extFeatures) == 92, "extFeatures offset drifted");
static_assert(offsetof(CpuInfo, l1CacheKB) == 100, "l1CacheKB offset drifted");
static_assert(offsetof(CpuInfo, l2CacheKB) == 104, "l2CacheKB offset drifted");
static_assert(offsetof(CpuInfo, l3CacheKB) == 108, "l3CacheKB offset drifted");
static_assert(offsetof(CpuInfo, invariantTscSupported) == 124, "invariantTscSupported offset drifted");
static_assert(offsetof(CpuInfo, virtualizationVendor) == 128, "virtualizationVendor offset drifted");
static_assert(offsetof(CpuInfo, virtualizationSupported) == 140, "virtualizationSupported offset drifted");
static_assert(offsetof(CpuInfo, avxSupported) == 144, "avxSupported offset drifted");
static_assert(offsetof(CpuInfo, avx2Supported) == 148, "avx2Supported offset drifted");
static_assert(offsetof(CpuInfo, avx512Supported) == 152, "avx512Supported offset drifted");
static_assert(offsetof(CpuInfo, aesSupported) == 156, "aesSupported offset drifted");
static_assert(offsetof(CpuInfo, shaSupported) == 160, "shaSupported offset drifted");

static bool osEnablesYmm() {
  int r[4] = {};
  __cpuid(r, 1);
  if (((r[2] >> 27) & 1) == 0) return false;
  return (_xgetbv(0) & 6) == 6;
}

static bool osEnablesZmm() {
  int r[4] = {};
  __cpuid(r, 1);
  if (((r[2] >> 27) & 1) == 0) return false;
  return (_xgetbv(0) & 0xE0) == 0xE0;
}

// Mirrors the deterministic-cache path in cpu_identify (leaf 4, else
// leaf 0x8000001D). Returns false when neither leaf starts with a valid
// level, i.e. when the asm falls back to the legacy AMD leaves.
static bool expectedCacheSizes(unsigned* l1, unsigned* l2, unsigned* l3) {
  *l1 = *l2 = *l3 = 0;
  int r[4] = {};
  __cpuid(r, 0);
  const unsigned maxLeaf = static_cast<unsigned>(r[0]);
  __cpuid(r, 0x80000000);
  const unsigned maxExt = static_cast<unsigned>(r[0]);

  unsigned leaf = 0;
  if (maxLeaf >= 4) {
    __cpuidex(r, 4, 0);
    if ((static_cast<unsigned>(r[0]) & 0x1F) != 0) leaf = 4;
  }
  if (leaf == 0 && maxExt >= 0x8000001D) {
    __cpuidex(r, static_cast<int>(0x8000001D), 0);
    if ((static_cast<unsigned>(r[0]) & 0x1F) != 0) leaf = 0x8000001D;
  }
  if (leaf == 0) return false;

  for (unsigned sub = 0; sub < 10; ++sub) {
    int c[4] = {};
    __cpuidex(c, static_cast<int>(leaf), static_cast<int>(sub));
    const unsigned type = static_cast<unsigned>(c[0]) & 0x1F;
    if (type == 0) break;
    const unsigned line = (static_cast<unsigned>(c[1]) & 0xFFF) + 1;
    const unsigned parts = ((static_cast<unsigned>(c[1]) >> 12) & 0x3FF) + 1;
    const unsigned ways = ((static_cast<unsigned>(c[1]) >> 22) & 0x3FF) + 1;
    const unsigned sets = static_cast<unsigned>(c[2]) + 1;
    const unsigned kb = (line * parts * ways * sets + 1023) / 1024;
    if (type == 1) *l1 = kb;
    else if (type == 2 && *l1 == 0) *l1 = kb;
    else if (type == 3) *l2 = kb;
    else if (type == 4) *l3 = kb;
  }
  return true;
}

TEST_CASE("cpu_identify matches raw CPUID for family/model/stepping/features") {
  CpuInfo info;
  std::memset(&info, 0xCD, sizeof(info));
  cpu_identify(&info);

  int r[4] = {};
  __cpuid(r, 0);
  const unsigned maxLeaf = static_cast<unsigned>(r[0]);

  char vendor[13] = {};
  std::memcpy(vendor + 0, &r[1], 4);
  std::memcpy(vendor + 4, &r[3], 4);
  std::memcpy(vendor + 8, &r[2], 4);
  CHECK(std::strlen(info.vendor) == 12);
  CHECK(std::memcmp(info.vendor, vendor, 12) == 0);

  CHECK(info.brand[48] == '\0');
  CHECK(std::strlen(info.brand) <= 48);

  if (maxLeaf >= 1) {
    __cpuid(r, 1);
    const unsigned ver = static_cast<unsigned>(r[0]);
    const unsigned baseFamily = (ver >> 8) & 0xF;

    unsigned family = baseFamily;
    if (baseFamily == 0xF) family += (ver >> 20) & 0xFF;

    unsigned model = (ver >> 4) & 0xF;
    if (baseFamily == 6 || baseFamily == 0xF) model |= ((ver >> 16) & 0xF) << 4;

    const unsigned stepping = ver & 0xF;
    const unsigned logical = (static_cast<unsigned>(r[1]) >> 16) & 0xFF;
    const unsigned cacheLine = ((static_cast<unsigned>(r[1]) >> 8) & 0xFF) * 8u;
    const unsigned apic = (static_cast<unsigned>(r[1]) >> 24) & 0xFF;
    const unsigned ecx1 = static_cast<unsigned>(r[2]);

    CHECK(info.family == family);
    CHECK(info.model == model);
    CHECK(info.stepping == stepping);
    CHECK(info.featuresEdx == static_cast<unsigned>(r[3]));
    CHECK(info.featuresEcx == ecx1);
    CHECK(info.logicalCores == logical);
    CHECK(info.cacheLineSize == cacheLine);
    CHECK(info.apicId == apic);

    CHECK(info.physicalCores >= 1);
    CHECK(info.physicalCores <= info.logicalCores);

    unsigned ebx7 = 0;
    if (maxLeaf >= 7) {
      int r7[4] = {};
      __cpuidex(r7, 7, 0);
      ebx7 = static_cast<unsigned>(r7[1]);
      CHECK(info.extFeatures == ebx7);
    }

    const bool ymm = osEnablesYmm();
    const bool zmm = osEnablesZmm();
    CHECK(info.avxSupported == (((ecx1 >> 28) & 1) && ymm ? 1u : 0u));
    CHECK(info.avx2Supported == (((ebx7 >> 5) & 1) && ymm ? 1u : 0u));
    CHECK(info.avx512Supported == (((ebx7 >> 16) & 1) && zmm ? 1u : 0u));
    CHECK(info.aesSupported == ((ecx1 >> 25) & 1));
    CHECK(info.shaSupported == ((ebx7 >> 29) & 1));
  }

  // Cache sizes: exact match against the deterministic leaf formula when
  // available, loose sanity for the legacy AMD fallback path.
  unsigned eL1 = 0, eL2 = 0, eL3 = 0;
  if (expectedCacheSizes(&eL1, &eL2, &eL3)) {
    CHECK(info.l1CacheKB == eL1);
    CHECK(info.l2CacheKB == eL2);
    CHECK(info.l3CacheKB == eL3);
  } else {
    CHECK(info.l1CacheKB <= 1048576);
    CHECK(info.l2CacheKB <= 16777216);
    CHECK(info.l3CacheKB <= 67108864);
  }

  // Invariant TSC.
  {
    int re[4] = {};
    __cpuid(re, 0x80000000);
    unsigned expect = 0;
    if (static_cast<unsigned>(re[0]) >= 0x80000007u) {
      __cpuid(re, 0x80000007);
      expect = (static_cast<unsigned>(re[3]) >> 8) & 1;
    }
    CHECK(info.invariantTscSupported == expect);
  }

  // Virtualisation: SVM preferred over VMX, vendor 0/1/2.
  {
    int re[4] = {};
    __cpuid(re, 0x80000000);
    unsigned vmx = 0, svm = 0;
    if (static_cast<unsigned>(re[0]) >= 0x80000001u) {
      __cpuid(re, 1);
      vmx = (static_cast<unsigned>(re[2]) >> 5) & 1;
      __cpuid(re, 0x80000001);
      svm = (static_cast<unsigned>(re[2]) >> 2) & 1;
    } else {
      __cpuid(re, 1);
      vmx = (static_cast<unsigned>(re[2]) >> 5) & 1;
    }
    CHECK(info.virtualizationSupported == ((vmx || svm) ? 1u : 0u));
    if (svm) CHECK(info.virtualizationVendor == 2u);
    else if (vmx) CHECK(info.virtualizationVendor == 1u);
    else CHECK(info.virtualizationVendor == 0u);
  }

  // Fields the asm deliberately leaves untouched must be zero even when
  // the caller passes an uninitialised struct (the old 96-byte clear
  // missed them).
  static const unsigned kTailOffsets[] = {116, 120, 132, 136};
  for (unsigned off : kTailOffsets) {
    unsigned v = 0;
    std::memcpy(&v, reinterpret_cast<const char*>(&info) + off, 4);
    CHECK(v == 0);
  }
}

TEST_CASE("cpu_identify handles a null output pointer") {
  cpu_identify(nullptr);
}

TEST_CASE("cpu_read_xcr0 matches _xgetbv") {
  int r[4] = {};
  __cpuid(r, 1);
  if (((r[2] >> 27) & 1) != 0) {
    CHECK(cpu_read_xcr0() == _xgetbv(0));
  } else {
    CHECK(cpu_read_xcr0() == 0);
  }
}

TEST_CASE("cpu_supports_invariant_tsc matches CPUID 80000007h EDX[8]") {
  int r[4] = {};
  __cpuid(r, 0x80000000);
  int expected = 0;
  if (static_cast<unsigned>(r[0]) >= 0x80000007u) {
    __cpuid(r, 0x80000007);
    expected = (r[3] >> 8) & 1;
  }
  CHECK(cpu_supports_invariant_tsc() == expected);
}

TEST_CASE("cpu_hypervisor_present matches CPUID leaf 1 ECX[31]") {
  int r[4] = {};
  __cpuid(r, 1);
  CHECK(cpu_hypervisor_present() == ((r[2] >> 31) & 1));
}
