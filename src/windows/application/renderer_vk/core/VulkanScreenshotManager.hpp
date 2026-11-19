#pragma once

#include <cstdint>
#include <mutex>
#include <vector>
#include <string>
#include <functional>
#include "vulkan-headers/vulkan.h"

namespace monix::vk {

enum class ScreenshotState : uint8_t {
    Idle,
    Requested,
    StagingReady,
    CopyPending,
    ReadbackReady,
    Writing,
    Complete,
    Error
};

struct ScreenshotRequest {
    uint32_t id = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    VkFormat format = VK_FORMAT_B8G8R8A8_UNORM;
    std::string outputPath;
    ScreenshotState state = ScreenshotState::Idle;
    uint64_t timestampMs = 0;
    VkFence readbackFence = VK_NULL_HANDLE;
    bool fenceSignaled = false;
};

class VulkanScreenshotManager {
public:
    static constexpr uint32_t kMaxConcurrentScreenshots = 2;
    static constexpr uint32_t kMaxScreenshotDimension = 8192;
    static constexpr uint64_t kMinIntervalMs = 500;
    static constexpr VkDeviceSize kMaxScreenshotMemory = 256ULL * 1024 * 1024;

    struct Stats {
        uint32_t totalRequests = 0;
        uint32_t activeRequests = 0;
        uint32_t completedRequests = 0;
        uint32_t failedRequests = 0;
        uint32_t dedupRejections = 0;
        uint64_t totalPixelsWritten = 0;
    };

    uint32_t requestScreenshot(uint32_t w, uint32_t h, const char* path, uint64_t nowMs) {
        std::lock_guard lock(mtx_);
        if (activeRequests_.size() >= kMaxConcurrentScreenshots) return 0;
        if (w == 0 || h == 0 || w > kMaxScreenshotDimension || h > kMaxScreenshotDimension) return 0;
        if (nowMs - lastRequestMs_ < kMinIntervalMs) {
            stats_.dedupRejections++;
            return 0;
        }
        VkDeviceSize memSize = static_cast<VkDeviceSize>(w) * h * 4;
        if (memSize > kMaxScreenshotMemory) return 0;

        ScreenshotRequest req{};
        req.id = nextId_++;
        req.width = w;
        req.height = h;
        req.outputPath = path ? path : "";
        req.state = ScreenshotState::Requested;
        req.timestampMs = nowMs;

        activeRequests_.push_back(req);
        stats_.totalRequests++;
        stats_.activeRequests++;
        lastRequestMs_ = nowMs;
        return req.id;
    }

    void transitionToStagingReady(uint32_t id, VkFence fence) {
        std::lock_guard lock(mtx_);
        for (auto& req : activeRequests_) {
            if (req.id == id && req.state == ScreenshotState::Requested) {
                req.state = ScreenshotState::StagingReady;
                req.readbackFence = fence;
                return;
            }
        }
    }

    void transitionToCopyPending(uint32_t id) {
        std::lock_guard lock(mtx_);
        for (auto& req : activeRequests_) {
            if (req.id == id && req.state == ScreenshotState::StagingReady) {
                req.state = ScreenshotState::CopyPending;
                return;
            }
        }
    }

    void transitionToReadbackReady(uint32_t id, bool fenceSignaled) {
        std::lock_guard lock(mtx_);
        for (auto& req : activeRequests_) {
            if (req.id == id && req.state == ScreenshotState::CopyPending) {
                req.state = ScreenshotState::ReadbackReady;
                req.fenceSignaled = fenceSignaled;
                return;
            }
        }
    }

    void completeScreenshot(uint32_t id) {
        std::lock_guard lock(mtx_);
        for (auto it = activeRequests_.begin(); it != activeRequests_.end(); ++it) {
            if (it->id == id) {
                it->state = ScreenshotState::Complete;
                stats_.activeRequests--;
                stats_.completedRequests++;
                stats_.totalPixelsWritten += static_cast<uint64_t>(it->width) * it->height;
                activeRequests_.erase(it);
                return;
            }
        }
    }

    void failScreenshot(uint32_t id) {
        std::lock_guard lock(mtx_);
        for (auto it = activeRequests_.begin(); it != activeRequests_.end(); ++it) {
            if (it->id == id) {
                it->state = ScreenshotState::Error;
                stats_.activeRequests--;
                stats_.failedRequests++;
                activeRequests_.erase(it);
                return;
            }
        }
    }

    Stats getStats() const {
        std::lock_guard lock(mtx_);
        return stats_;
    }

    bool hasActiveScreenshots() const {
        std::lock_guard lock(mtx_);
        return !activeRequests_.empty();
    }

    void clear() {
        std::lock_guard lock(mtx_);
        activeRequests_.clear();
        stats_ = {};
        nextId_ = 1;
        lastRequestMs_ = 0;
    }

private:
    mutable std::mutex mtx_;
    std::vector<ScreenshotRequest> activeRequests_;
    Stats stats_{};
    uint32_t nextId_ = 1;
    uint64_t lastRequestMs_ = 0;
};

inline VulkanScreenshotManager& GlobalScreenshotManager() {
    static VulkanScreenshotManager manager;
    return manager;
}

}
