#pragma once

#include <cstdint>
#include <vector>
#include <mutex>
#include <chrono>
#include "vulkan-headers/vulkan.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace monix::vk {

enum class StressTestType : uint8_t {
    RapidCreateDestroy,
    ConcurrentSubmit,
    RapidLayoutTransition,
    DescriptorPoolExhaustion,
    MemoryAllocationSpike,
    SwapchainResizeStress,
    CommandBufferFlood
};

struct StressTestResult {
    StressTestType type = StressTestType::RapidCreateDestroy;
    uint32_t iterations = 0;
    uint32_t successes = 0;
    uint32_t failures = 0;
    VkResult firstFailure = VK_SUCCESS;
    double durationMs = 0.0;
    bool completed = false;
};

class VulkanStressTestHarness {
public:
    static constexpr uint32_t kMaxConcurrentTests = 4;

    void setEnabled(bool enabled) { enabled_ = enabled; }
    bool isEnabled() const { return enabled_; }

    void setMaxIterations(uint32_t max) { maxIterations_ = max; }
    uint32_t getMaxIterations() const { return maxIterations_; }

    void setTimeoutMs(uint32_t ms) { timeoutMs_ = ms; }

    StressTestResult beginTest(StressTestType type) {
        std::lock_guard lock(mtx_);
        StressTestResult r;
        r.type = type;
        r.iterations = 0;
        r.successes = 0;
        r.failures = 0;
        activeTests_++;
        return r;
    }

    void recordSuccess(StressTestResult& result) {
        result.iterations++;
        result.successes++;
    }

    void recordFailure(StressTestResult& result, VkResult error) {
        result.iterations++;
        result.failures++;
        if (result.firstFailure == VK_SUCCESS)
            result.firstFailure = error;
    }

    void endTest(StressTestResult& result, double durationMs) {
        result.durationMs = durationMs;
        result.completed = true;
        std::lock_guard lock(mtx_);
        activeTests_ = (activeTests_ > 0) ? activeTests_ - 1 : 0;
        results_.push_back(result);
    }

    bool canStartTest() const {
        std::lock_guard lock(mtx_);
        return activeTests_ < kMaxConcurrentTests;
    }

    bool shouldAbort() const {
        std::lock_guard lock(mtx_);
        return abortRequested_;
    }

    void requestAbort() {
        std::lock_guard lock(mtx_);
        abortRequested_ = true;
    }

    void resetAbort() {
        std::lock_guard lock(mtx_);
        abortRequested_ = false;
    }

    std::vector<StressTestResult> getResults() const {
        std::lock_guard lock(mtx_);
        return results_;
    }

    void clearResults() {
        std::lock_guard lock(mtx_);
        results_.clear();
    }

    bool isDeviceHealthy(VkResult lastResult) const {
        if (!enabled_) return true;
        if (lastResult == VK_ERROR_DEVICE_LOST) return false;
        return true;
    }

    bool isWithinBudget(VkDeviceSize currentAlloc, VkDeviceSize budget) const {
        if (!enabled_) return true;
        return currentAlloc < budget;
    }

private:
    mutable std::mutex mtx_;
    bool enabled_ = false;
    uint32_t maxIterations_ = 1000;
    uint32_t timeoutMs_ = 5000;
    uint32_t activeTests_ = 0;
    bool abortRequested_ = false;
    std::vector<StressTestResult> results_;
};

inline VulkanStressTestHarness& GlobalStressTestHarness() {
    static VulkanStressTestHarness inst;
    return inst;
}

}
