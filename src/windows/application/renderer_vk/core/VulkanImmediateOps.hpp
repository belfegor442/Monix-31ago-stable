#pragma once

#include <cstdint>
#include <mutex>
#include <vector>
#include "vulkan-headers/vulkan.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace monix::vk {

enum class ImmediateOpState : uint8_t {
    Idle,
    Recording,
    Submitted,
    WaitComplete,
    Complete,
    Error
};

struct ImmediateOp {
    uint32_t id = 0;
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    VkCommandPool pool = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    VkImage image = VK_NULL_HANDLE;
    VkImageLayout oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VkImageLayout newLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    ImmediateOpState state = ImmediateOpState::Idle;
    bool withFrameGuard = false;
    uint32_t frameIndex = 0;
};

class VulkanImmediateOps {
public:
    static constexpr uint32_t kMaxImmediateOps = 4;

    struct Stats {
        uint32_t totalOps = 0;
        uint32_t activeOps = 0;
        uint32_t completedOps = 0;
        uint32_t failedOps = 0;
        uint32_t frameConflicts = 0;
    };

    bool isFrameSafe(bool frameActive) const {
        std::lock_guard lock(mtx_);
        if (frameActive && activeOps_ > 0) {
            const_cast<VulkanImmediateOps*>(this)->stats_.frameConflicts++;
            return false;
        }
        return true;
    }

    uint32_t beginOp(VkCommandBuffer cmd, VkCommandPool pool, VkFence fence,
                     VkImage image, VkImageLayout oldLayout, VkImageLayout newLayout,
                     bool frameActive) {
        std::lock_guard lock(mtx_);
        if (activeOps_ >= kMaxImmediateOps) return 0;
        if (frameActive) {
            stats_.frameConflicts++;
            return 0;
        }
        ImmediateOp op{};
        op.id = nextId_++;
        op.cmd = cmd;
        op.pool = pool;
        op.fence = fence;
        op.image = image;
        op.oldLayout = oldLayout;
        op.newLayout = newLayout;
        op.state = ImmediateOpState::Recording;
        op.withFrameGuard = frameActive;
        activeOps_++;
        stats_.totalOps++;
        stats_.activeOps = activeOps_;
        return op.id;
    }

    void onSubmitted(uint32_t) {
        std::lock_guard lock(mtx_);
        activeOps_ = (activeOps_ > 0) ? activeOps_ - 1 : 0;
        stats_.activeOps = activeOps_;
        stats_.completedOps++;
    }

    void onFailed(uint32_t) {
        std::lock_guard lock(mtx_);
        activeOps_ = (activeOps_ > 0) ? activeOps_ - 1 : 0;
        stats_.activeOps = activeOps_;
        stats_.failedOps++;
    }

    Stats getStats() const {
        std::lock_guard lock(mtx_);
        return stats_;
    }

    void clear() {
        std::lock_guard lock(mtx_);
        stats_ = {};
        activeOps_ = 0;
        nextId_ = 1;
    }

private:
    mutable std::mutex mtx_;
    Stats stats_{};
    uint32_t activeOps_ = 0;
    uint32_t nextId_ = 1;
};

inline VulkanImmediateOps& GlobalImmediateOps() {
    static VulkanImmediateOps ops;
    return ops;
}

}
