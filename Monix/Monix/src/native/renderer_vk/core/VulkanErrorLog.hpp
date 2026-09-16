#pragma once

#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include "VkResultClassifier.hpp"

namespace monix::vk {

enum class ErrorPolicy : uint8_t {
    ContinueOnRecoverable,
    AbortOnRecoverable,
    AbortOnAny,
    IgnoreAll
};

struct VulkanErrorEntry {
    VkResult result = VK_SUCCESS;
    VkResultClass classification = VkResultClass::Success;
    std::string operation;
    std::string resource;
    uint32_t frameIndex = 0;
    uint64_t timestampNs = 0;
    bool reported = false;
};

class VulkanErrorLog {
public:
    using Callback = std::function<void(const VulkanErrorEntry&)>;

    void setPolicy(ErrorPolicy p) { std::lock_guard lock(mtx_); policy_ = p; }
    ErrorPolicy policy() const { std::lock_guard lock(mtx_); return policy_; }

    void onError(VkResult r, const char* op, const char* res = "", uint32_t frame = 0) {
        auto classification = ClassifyVkResult(r);
        if (classification == VkResultClass::Success) return;

        VulkanErrorEntry entry{};
        entry.result = r;
        entry.classification = classification;
        entry.operation = op ? op : "unknown";
        entry.resource = res ? res : "";
        entry.frameIndex = frame;

        {
            std::lock_guard lock(mtx_);
            recentErrors_.push_back(entry);
            if (recentErrors_.size() > kMaxRecent) recentErrors_.erase(recentErrors_.begin());
            totalErrors_++;
            if (classification == VkResultClass::ErrorDeviceLost) deviceLostCount_++;
            if (classification == VkResultClass::ErrorOutOfMemory) oomCount_++;
        }

        if (callback_) callback_(entry);

        if (policy_ == ErrorPolicy::AbortOnAny ||
            (policy_ == ErrorPolicy::AbortOnRecoverable && classification != VkResultClass::Warning) ||
            classification == VkResultClass::ErrorDeviceLost) {
            abortRequested_.store(true, std::memory_order_release);
        }
    }

    bool abortRequested() const { return abortRequested_.load(std::memory_order_acquire); }
    void clearAbort() { abortRequested_.store(false, std::memory_order_release); }

    uint64_t totalErrors() const { std::lock_guard lock(mtx_); return totalErrors_; }
    uint64_t deviceLostCount() const { std::lock_guard lock(mtx_); return deviceLostCount_; }
    uint64_t oomCount() const { std::lock_guard lock(mtx_); return oomCount_; }

    std::vector<VulkanErrorEntry> recentErrors(int count = 20) const {
        std::lock_guard lock(mtx_);
        std::vector<VulkanErrorEntry> result;
        int start = static_cast<int>(recentErrors_.size()) - count;
        if (start < 0) start = 0;
        for (int i = start; i < static_cast<int>(recentErrors_.size()); i++) {
            result.push_back(recentErrors_[i]);
        }
        return result;
    }

    void setCallback(Callback cb) { std::lock_guard lock(mtx_); callback_ = std::move(cb); }

    void reset() {
        std::lock_guard lock(mtx_);
        recentErrors_.clear();
        totalErrors_ = 0;
        deviceLostCount_ = 0;
        oomCount_ = 0;
        abortRequested_.store(false, std::memory_order_release);
    }

private:
    static constexpr size_t kMaxRecent = 256;
    mutable std::mutex mtx_;
    ErrorPolicy policy_ = ErrorPolicy::ContinueOnRecoverable;
    std::vector<VulkanErrorEntry> recentErrors_;
    uint64_t totalErrors_ = 0;
    uint64_t deviceLostCount_ = 0;
    uint64_t oomCount_ = 0;
    std::atomic<bool> abortRequested_{false};
    Callback callback_;
};

inline VulkanErrorLog& GlobalVulkanErrorLog() {
    static VulkanErrorLog log;
    return log;
}

}
