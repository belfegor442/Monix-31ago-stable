#pragma once

#include <cstdint>
#include <mutex>
#include <atomic>
#include "vulkan-headers/vulkan.h"

namespace monix::vk {

enum class DeviceLostRecovery : uint8_t {
    None,
    Detected,
    QueueDrainPending,
    DeviceWaitComplete,
    DestroyPending,
    ReinitPending,
    ReinitComplete,
    Failed
};

enum class FrameAbortReason : uint8_t {
    None,
    FenceTimeout,
    AcquireOutOfDate,
    AcquireFailed,
    BeginCommandBufferFailed,
    SubmitFailed,
    PresentFailed,
    DeviceLost,
    ShutdownRequested
};

struct FrameLifecycleState {
    bool frameActive = false;
    bool abortRequested = false;
    FrameAbortReason abortReason = FrameAbortReason::None;
    DeviceLostRecovery deviceLostState = DeviceLostRecovery::None;
    uint32_t abortFrameIndex = 0;
    uint64_t abortTimestampMs = 0;
    uint32_t consecutiveTimeouts = 0;
    uint32_t consecutiveDeviceLost = 0;
    static constexpr uint32_t kMaxConsecutiveTimeouts = 3;
    static constexpr uint32_t kMaxConsecutiveDeviceLost = 2;
};

class VulkanFrameLifecycle {
public:
    struct Stats {
        uint64_t totalFrames = 0;
        uint64_t abortedFrames = 0;
        uint64_t deviceLostEvents = 0;
        uint64_t successfulRecoveries = 0;
        uint64_t failedRecoveries = 0;
        uint32_t currentFrameIndex = 0;
    };

    void beginFrame(uint32_t frameIndex) {
        std::lock_guard lock(mtx_);
        state_.frameActive = true;
        state_.abortRequested = false;
        state_.abortReason = FrameAbortReason::None;
        state_.abortFrameIndex = 0;
        state_.abortTimestampMs = 0;
        stats_.totalFrames++;
        stats_.currentFrameIndex = frameIndex;
    }

    void requestAbort(FrameAbortReason reason, uint32_t frameIndex, uint64_t timestampMs) {
        std::lock_guard lock(mtx_);
        if (state_.abortRequested) return;
        state_.abortRequested = true;
        state_.abortReason = reason;
        state_.abortFrameIndex = frameIndex;
        state_.abortTimestampMs = timestampMs;
        state_.frameActive = false;
        stats_.abortedFrames++;
    }

    void endFrame() {
        std::lock_guard lock(mtx_);
        state_.frameActive = false;
        state_.consecutiveTimeouts = 0;
    }

    void onFenceTimeout() {
        std::lock_guard lock(mtx_);
        state_.consecutiveTimeouts++;
        if (state_.consecutiveTimeouts >= FrameLifecycleState::kMaxConsecutiveTimeouts) {
            requestAbortLocked(FrameAbortReason::FenceTimeout, stats_.currentFrameIndex, 0);
        }
    }

    void onDeviceLost() {
        std::lock_guard lock(mtx_);
        state_.consecutiveDeviceLost++;
        stats_.deviceLostEvents++;
        if (state_.consecutiveDeviceLost >= FrameLifecycleState::kMaxConsecutiveDeviceLost) {
            state_.deviceLostState = DeviceLostRecovery::Detected;
            requestAbortLocked(FrameAbortReason::DeviceLost, stats_.currentFrameIndex, 0);
        }
    }

    DeviceLostRecovery getDeviceLostState() const {
        std::lock_guard lock(mtx_);
        return state_.deviceLostState;
    }

    void transitionDeviceLost(DeviceLostRecovery newState) {
        std::lock_guard lock(mtx_);
        state_.deviceLostState = newState;
        if (newState == DeviceLostRecovery::ReinitComplete) {
            stats_.successfulRecoveries++;
            state_.consecutiveDeviceLost = 0;
        }
        if (newState == DeviceLostRecovery::Failed) {
            stats_.failedRecoveries++;
        }
    }

    bool isAborted() const {
        std::lock_guard lock(mtx_);
        return state_.abortRequested;
    }

    bool isFrameActive() const {
        std::lock_guard lock(mtx_);
        return state_.frameActive;
    }

    Stats getStats() const {
        std::lock_guard lock(mtx_);
        return stats_;
    }

    void clear() {
        std::lock_guard lock(mtx_);
        state_ = {};
        stats_ = {};
    }

private:
    void requestAbortLocked(FrameAbortReason reason, uint32_t frameIndex, uint64_t timestampMs) {
        if (state_.abortRequested) return;
        state_.abortRequested = true;
        state_.abortReason = reason;
        state_.abortFrameIndex = frameIndex;
        state_.abortTimestampMs = timestampMs;
        state_.frameActive = false;
        stats_.abortedFrames++;
    }

    mutable std::mutex mtx_;
    FrameLifecycleState state_{};
    Stats stats_{};
};

inline VulkanFrameLifecycle& GlobalFrameLifecycle() {
    static VulkanFrameLifecycle lifecycle;
    return lifecycle;
}

}
