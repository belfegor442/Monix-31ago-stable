// Monix runs doctest cases serially; avoid non-trivial TLS objects during CRT startup.
#define DOCTEST_CONFIG_NO_MULTITHREADING
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>
#include "../renderer_vk/test_runner.hpp"

int runDoctestTests() {
  monix::tests::traceStage("doctest: context construction");
  doctest::Context ctx;
  monix::tests::traceStage("doctest: context ready");
  ctx.setOption("reporters", "console");
  monix::tests::traceStage("doctest: running");
  const int result = ctx.run();
  monix::tests::traceStage("doctest: completed");
  return result;
}