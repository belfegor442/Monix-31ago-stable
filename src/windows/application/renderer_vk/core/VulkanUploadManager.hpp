#pragma once

#include <cstdint>
#include <mutex>
#include <vector>
#include "vulkan-headers/vulkan.h"

namespace monix::vk {

enum class UploadState : uint8_t {
    Idle,
    StagingReady,
    CopyPending,
    SubmitPending,
    Complete,
    Error
};

struct UploadRequest {
    uint32_t id = 0;
    VkBuffer stagingBuffer = VK_NULL_HANDLE;
    VkImage targetImage = VK_NULL_HANDLE;
    uint32_t width = 0;
    uint32_t height = 0;
    VkDeviceSize dataSize = 0;
    UploadState state = UploadState::Idle;
    bool blitToSwapchain = false;
    uint32_t frameIndex = 0;
};

class VulkanUploadManager {
public:
    static constexpr uint32_t kMaxConcurrentUploads = 4;
    static constexpr uint32_t kMaxStagingRingSize = 4;
    static constexpr VkDeviceSize kMaxStagingSize = 64ULL * 1024 * 1024;

    struct Stats {
        uint32_t totalUploads = 0;
        uint32_t activeUploads = 0;
        uint32_t completedUploads = 0;
        uint32_t failedUploads = 0;
        VkDeviceSize totalBytesUploaded = 0;
    };

    uint32_t beginUpload(VkBuffer staging, VkImage target, uint32_t w, uint32_t h,
                         VkDeviceSize size, bool blit, uint32_t frameIndex) {
        std::lock_guard lock(mtx_);
        if (activeUploads_.size() >= kMaxConcurrentUploads) return 0;
        if (size > kMaxStagingSize) return 0;

        UploadRequest req{};
        req.id = nextId_++;
        req.stagingBuffer = staging;
        req.targetImage = target;
        req.width = w;
        req.height = h;
        req.dataSize = size;
        req.state = UploadState::StagingReady;
        req.blitToSwapchain = blit;
        req.frameIndex = frameIndex;

        activeUploads_.push_back(req);
        stats_.totalUploads++;
        stats_.activeUploads++;
        return req.id;
    }

    void transitionToCopyPending(uint32_t id) {
        std::lock_guard lock(mtx_);
        for (auto& req : activeUploads_) {
            if (req.id == id && req.state == UploadState::StagingReady) {
                req.state = UploadState::CopyPending;
                return;
            }
        }
    }

    void transitionToSubmitPending(uint32_t id) {
        std::lock_guard lock(mtx_);
        for (auto& req : activeUploads_) {
            if (req.id == id && req.state == UploadState::CopyPending) {
                req.state = UploadState::SubmitPending;
                return;
            }
        }
    }

    void completeUpload(uint32_t id) {
        std::lock_guard lock(mtx_);
        for (auto it = activeUploads_.begin(); it != activeUploads_.end(); ++it) {
            if (it->id == id) {
                it->state = UploadState::Complete;
                stats_.activeUploads--;
                stats_.completedUploads++;
                stats_.totalBytesUploaded += it->dataSize;
                activeUploads_.erase(it);
                return;
            }
        }
    }

    void failUpload(uint32_t id) {
        std::lock_guard lock(mtx_);
        for (auto it = activeUploads_.begin(); it != activeUploads_.end(); ++it) {
            if (it->id == id) {
                it->state = UploadState::Error;
                stats_.activeUploads--;
                stats_.failedUploads++;
                activeUploads_.erase(it);
                return;
            }
        }
    }

    Stats getStats() const {
        std::lock_guard lock(mtx_);
        return stats_;
    }

    bool hasActiveUploads() const {
        std::lock_guard lock(mtx_);
        return !activeUploads_.empty();
    }

    void clear() {
        std::lock_guard lock(mtx_);
        activeUploads_.clear();
        stats_ = {};
        nextId_ = 1;
    }

private:
    mutable std::mutex mtx_;
    std::vector<UploadRequest> activeUploads_;
    Stats stats_{};
    uint32_t nextId_ = 1;
};

inline VulkanUploadManager& GlobalUploadManager() {
    static VulkanUploadManager manager;
    return manager;
}

}
