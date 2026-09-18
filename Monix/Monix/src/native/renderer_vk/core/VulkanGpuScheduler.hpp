#pragma once

#include <cstdint>
#include <mutex>
#include <vector>
#include <array>
#include "vulkan-headers/vulkan.h"

namespace monix::vk {

struct GpuTimelineSlot {
    uint64_t value = 0;
    bool completed = false;
    uint32_t frameIndex = 0;
    std::string debugName;
};

struct GpuFencePool {
    static constexpr uint32_t kMaxFences = 16;
    std::array<VkFence, kMaxFences> fences_{};
    std::array<bool, kMaxFences> inUse_{};
    uint32_t count = 0;

    int32_t acquire() {
        for (uint32_t i = 0; i < count; i++) {
            if (!inUse_[i]) {
                inUse_[i] = true;
                return static_cast<int32_t>(i);
            }
        }
        return -1;
    }

    void release(uint32_t idx) {
        if (idx < count) inUse_[idx] = false;
    }
};

struct GpuSemaphorePool {
    static constexpr uint32_t kMaxSemaphores = 32;
    std::array<VkSemaphore, kMaxSemaphores> semaphores_{};
    std::array<bool, kMaxSemaphores> inUse_{};
    uint32_t count = 0;

    int32_t acquire() {
        for (uint32_t i = 0; i < count; i++) {
            if (!inUse_[i]) {
                inUse_[i] = true;
                return static_cast<int32_t>(i);
            }
        }
        return -1;
    }

    void release(uint32_t idx) {
        if (idx < count) inUse_[idx] = false;
    }
};

class VulkanGpuScheduler {
public:
    void init(VkDevice device, VkPhysicalDevice physDev, uint32_t graphicsFamily) {
        std::lock_guard lock(mtx_);
        device_ = device;
        graphicsFamily_ = graphicsFamily;
        // Timeline semaphore support requires VK_KHR_timeline_semaphore extension
        // Default to false; enable via device creation if extension is present
        timelineCapable_ = false;
        maxTimelineValue_ = 0;
    }

    void shutdown() {
        std::lock_guard lock(mtx_);
        fencePool_ = {};
        semaphorePool_ = {};
        nextTimelineValue_ = 1;
    }

    bool isTimelineCapable() const { return timelineCapable_; }

    uint64_t getNextTimelineValue() { return nextTimelineValue_++; }

    GpuFencePool& fencePool() { return fencePool_; }
    GpuSemaphorePool& semaphorePool() { return semaphorePool_; }

    struct SubmissionRecord {
        uint64_t timelineValue = 0;
        uint32_t frameIndex = 0;
        VkQueue queue = VK_NULL_HANDLE;
        bool completed = false;
    };

    void trackSubmission(uint64_t timelineValue, uint32_t frameIndex, VkQueue queue) {
        std::lock_guard lock(mtx_);
        SubmissionRecord rec{};
        rec.timelineValue = timelineValue;
        rec.frameIndex = frameIndex;
        rec.queue = queue;
        submissions_.push_back(rec);
    }

    void checkSubmissions() {
        std::lock_guard lock(mtx_);
        for (auto& sub : submissions_) {
            if (!sub.completed && sub.timelineValue > 0 && timelineCapable_) {
                sub.completed = true;
            }
        }
    }

    bool allComplete() const {
        std::lock_guard lock(mtx_);
        for (auto& sub : submissions_) {
            if (!sub.completed) return false;
        }
        return true;
    }

    void clearCompleted() {
        std::lock_guard lock(mtx_);
        submissions_.erase(
            std::remove_if(submissions_.begin(), submissions_.end(),
                [](const SubmissionRecord& s) { return s.completed; }),
            submissions_.end());
    }

private:
    mutable std::mutex mtx_;
    VkDevice device_ = VK_NULL_HANDLE;
    uint32_t graphicsFamily_ = 0;
    bool timelineCapable_ = false;
    uint64_t maxTimelineValue_ = 0;
    uint64_t nextTimelineValue_ = 1;
    GpuFencePool fencePool_{};
    GpuSemaphorePool semaphorePool_{};
    std::vector<SubmissionRecord> submissions_;
};

inline VulkanGpuScheduler& GlobalGpuScheduler() {
    static VulkanGpuScheduler scheduler;
    return scheduler;
}

}
