#include <doctest/doctest.h>

#include "../../../src/windows/support/kernel/KernelDiagnostics.hpp"

TEST_CASE("Kernel boot checks stay bounded while extended self-tests remain available") {
  monix::kernel::KernelDiagnostics bootDiagnostics(false);
  monix::kernel::KernelDiagnostics fullDiagnostics(true);

  CHECK(bootDiagnostics.Groups().size() == 11);
  CHECK(bootDiagnostics.TotalTests() == 68);
  CHECK(fullDiagnostics.TotalTests() > bootDiagnostics.TotalTests());
  CHECK(fullDiagnostics.Groups().size() > bootDiagnostics.Groups().size());
}
