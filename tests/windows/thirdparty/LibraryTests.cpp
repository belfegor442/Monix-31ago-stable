#include <doctest/doctest.h>

#include <fmt/format.h>
#include <nlohmann/json.hpp>
#include <spdlog/sinks/ostream_sink.h>
#include <spdlog/spdlog.h>
#include <stb/stb_image.h>

#include <sstream>
#include <string>

TEST_CASE("nlohmann/json serializes a log record with correct escaping") {
  nlohmann::json record;
  record["level"] = "CRITICAL";
  record["message"] = "quote \" backslash \\ newline \n end";
  record["event_id"] = 42;
  record["repeat_count"] = 1;

  const std::string dumped = record.dump();
  const auto parsed = nlohmann::json::parse(dumped);

  CHECK(parsed.at("level").get<std::string>() == "CRITICAL");
  CHECK(parsed.at("event_id").get<int>() == 42);
  CHECK(parsed.at("message").get<std::string>() ==
        "quote \" backslash \\ newline \n end");
}

TEST_CASE("nlohmann/json rejects malformed input instead of crashing") {
  CHECK_THROWS((void)nlohmann::json::parse("{not json"));
}

TEST_CASE("fmt formats telemetry values with units") {
  CHECK(fmt::format("{:.1f} MB/s", 291.675) == "291.7 MB/s");
  CHECK(fmt::format("{}C at {:.0f}%", 85, 97.4) == "85C at 97%");
  CHECK(fmt::format("ANOM-{}-{}", "cpu.pct", 1234) ==
        std::string("ANOM-cpu.pct-1234"));
}

TEST_CASE("stb_image decodes an embedded 1x1 RGBA PNG") {
  static const unsigned char kPng1x1[] = {
      0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D,
      0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
      0x08, 0x06, 0x00, 0x00, 0x00, 0x1F, 0x15, 0xC4, 0x89, 0x00, 0x00, 0x00,
      0x01, 0x73, 0x52, 0x47, 0x42, 0x00, 0xAE, 0xCE, 0x1C, 0xE9, 0x00, 0x00,
      0x00, 0x04, 0x67, 0x41, 0x4D, 0x41, 0x00, 0x00, 0xB1, 0x8F, 0x0B, 0xFC,
      0x61, 0x05, 0x00, 0x00, 0x00, 0x09, 0x70, 0x48, 0x59, 0x73, 0x00, 0x00,
      0x0E, 0xC3, 0x00, 0x00, 0x0E, 0xC3, 0x01, 0xC7, 0x6F, 0xA8, 0x64, 0x00,
      0x00, 0x00, 0x0D, 0x49, 0x44, 0x41, 0x54, 0x18, 0x57, 0x63, 0xE0, 0x12,
      0x91, 0xFB, 0x0F, 0x00, 0x01, 0xA4, 0x01, 0x3C, 0xBC, 0x4E, 0xA8, 0xF7,
      0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82};

  int w = 0;
  int h = 0;
  int comp = 0;
  unsigned char* pixels = stbi_load_from_memory(
      kPng1x1, static_cast<int>(sizeof(kPng1x1)), &w, &h, &comp, 4);
  REQUIRE(pixels != nullptr);
  CHECK(w == 1);
  CHECK(h == 1);
  CHECK(comp == 4);
  stbi_image_free(pixels);
}

TEST_CASE("stb_image reports malformed data without throwing") {
  static const unsigned char kGarbage[] = {0x00, 0x11, 0x22, 0x33, 0x44};
  int w = 0;
  int h = 0;
  int comp = 0;
  unsigned char* pixels = stbi_load_from_memory(
      kGarbage, static_cast<int>(sizeof(kGarbage)), &w, &h, &comp, 4);
  CHECK(pixels == nullptr);
}

TEST_CASE("spdlog writes records to a sink") {
  std::ostringstream stream;
  auto sink = std::make_shared<spdlog::sinks::ostream_sink_mt>(stream);
  auto logger = std::make_shared<spdlog::logger>("library-test", sink);
  logger->set_pattern("%v");

  logger->info("telemetry interval {} ms", 15000);
  logger->warn("storage.readBytesPerSec {}", "291.7 MB/s");
  logger->flush();

  const std::string out = stream.str();
  CHECK(out.find("telemetry interval 15000 ms") != std::string::npos);
  CHECK(out.find("291.7 MB/s") != std::string::npos);
}
