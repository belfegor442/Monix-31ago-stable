#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

int runDoctestTests() {
  doctest::Context ctx;
  ctx.setOption("reporters", "console");
  return ctx.run();
}
