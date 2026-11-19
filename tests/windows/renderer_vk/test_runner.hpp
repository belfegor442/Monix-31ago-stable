#pragma once

#include <string>
#include <vector>
#include <functional>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <windows.h>

namespace monix {
namespace tests {

struct TestCase {
    std::string name;
    std::function<bool()> fn;
};

struct TestResult {
    std::string name;
    bool passed;
    std::string error;
};

inline std::vector<TestResult>& allResults() {
    static std::vector<TestResult> results;
    return results;
}

inline void clearResults() {
    allResults().clear();
}

inline int failedCount() {
    int fail = 0;
    for (const auto& r : allResults()) {
        if (!r.passed) ++fail;
    }
    return fail;
}

inline void reportResult(const std::string& name, bool passed, const std::string& error = "") {
    // TEST_ASSERT already records a detailed failure before returning false.
    // The outer test runner must not add a second, empty failure for the same test.
    if (!passed && error.empty() && !allResults().empty()) {
        const auto& last = allResults().back();
        if (last.name == name && !last.passed && !last.error.empty()) return;
    }
    allResults().push_back({name, passed, error});
    if (passed) {
        fprintf(stdout, "  [PASS] %s\n", name.c_str());
    } else {
        fprintf(stdout, "  [FAIL] %s: %s\n", name.c_str(), error.c_str());
    }
    fflush(stdout);
}

inline void printSummary() {
    const auto& results = allResults();
    int pass = 0, fail = 0;
    for (const auto& r : results) {
        if (r.passed) ++pass; else ++fail;
    }
    fprintf(stdout, "\n=== Test Summary: %d passed, %d failed, %d total ===\n",
            pass, fail, static_cast<int>(results.size()));
    for (const auto& r : results) {
        fprintf(stdout, "  %s %s\n", r.passed ? "PASS" : "FAIL", r.name.c_str());
        if (!r.passed && !r.error.empty()) {
            fprintf(stdout, "    Cause: %s\n", r.error.c_str());
        }
    }
    fflush(stdout);
}

}  // namespace tests
}  // namespace monix

inline std::filesystem::path MonixTestRuntimeRoot() {
    wchar_t executablePath[32768]{};
    const DWORD length = GetModuleFileNameW(nullptr, executablePath, 32768);
    if (length == 0 || length >= 32768) {
        return std::filesystem::current_path();
    }
    return std::filesystem::path(executablePath).parent_path().parent_path();
}
namespace monix { namespace tests {
inline std::filesystem::path testTracePath() {
    return MonixTestRuntimeRoot() / "logs" / "test-trace.log";
}

inline void resetTrace() noexcept {
    try {
        const auto path = testTracePath();
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        std::ofstream output(path, std::ios::trunc);
        if (output) output << "=== Monix test trace ===\n";
    } catch (...) {}
}

inline void traceStage(const char* stage) noexcept {
    try {
        const auto path = testTracePath();
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        std::ofstream output(path, std::ios::app);
        if (output) output << stage << '\n';
    } catch (...) {}
}
}}
#define TEST_ASSERT(cond, msg) \
    do { if (!(cond)) { monix::tests::reportResult(testName, false, msg); return false; } } while(0)

#define TEST_ASSERT_EQ(a, b, msg) \
    do { if ((a) != (b)) { monix::tests::reportResult(testName, false, msg); return false; } } while(0)

#define RUN_VKTEST(fn) \
    do { \
        monix::tests::traceStage("BEGIN: " #fn); \
        std::string testName = #fn; \
        bool passed = false; \
        std::string error; \
        try { passed = fn(); } \
        catch (const std::exception& e) { error = e.what(); } \
        catch (...) { error = "exception"; } \
        monix::tests::reportResult(testName, passed, error); \
        monix::tests::traceStage("END: " #fn); \
    } while(0)
