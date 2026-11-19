#pragma once

#include <cstdint>
#include <vector>
#include <string>
#include <mutex>
#include "vulkan-headers/vulkan.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace monix::vk {

enum class DeviceLostReason : uint8_t {
    Unknown = 0,
    GPUHang,
    DriverReset,
    OutOfMemory,
    ShaderCompilationFailure,
    OutOfDeviceMemory,
    OutOfHostMemory,
    SurfaceLost,
    SwapchainOutOfDate,
    EventReset,
    Timeout
};

enum class RecoveryAction : uint8_t {
    NoAction = 0,
    ReinitDevice,
    RecreateSwapchain,
    ReleaseResources,
    ReinitAll
};

struct DeviceLostEvent {
    DeviceLostReason reason = DeviceLostReason::Unknown;
    VkResult rawResult = VK_SUCCESS;
    uint64_t timestamp = 0;
    RecoveryAction action = RecoveryAction::NoAction;
    bool recoveryAttempted = false;
    bool recoverySucceeded = false;
    std::string context;
};

struct DeviceLostRecoveryConfig {
    bool autoRecover = true;
    uint32_t maxRecoveryAttempts = 3;
    uint32_t recoveryCooldownMs = 5000;
    bool degradeQualityOnRecovery = true;
    bool enableAutoElevation = false;
    bool enableAutoFallback = true;
    bool forceNoDedicated = false;
};

class VulkanDeviceLostRecovery {
public:
    DeviceLostReason classifyError(VkResult result) const {
        switch (result) {
            case VK_ERROR_DEVICE_LOST: return DeviceLostReason::GPUHang;
            case VK_ERROR_OUT_OF_DEVICE_MEMORY: return DeviceLostReason::OutOfDeviceMemory;
            case VK_ERROR_OUT_OF_HOST_MEMORY: return DeviceLostReason::OutOfHostMemory;
            case VK_ERROR_SURFACE_LOST_KHR: return DeviceLostReason::SurfaceLost;
            case VK_ERROR_OUT_OF_DATE_KHR: return DeviceLostReason::SwapchainOutOfDate;
            case VK_TIMEOUT: return DeviceLostReason::Timeout;
            default: return DeviceLostReason::Unknown;
        }
    }

    RecoveryAction selectAction(DeviceLostReason reason) const {
        switch (reason) {
            case DeviceLostReason::SurfaceLost:
            case DeviceLostReason::SwapchainOutOfDate:
                return RecoveryAction::RecreateSwapchain;
            case DeviceLostReason::OutOfDeviceMemory:
            case DeviceLostReason::OutOfHostMemory:
                return RecoveryAction::ReleaseResources;
            case DeviceLostReason::GPUHang:
            case DeviceLostReason::DriverReset:
                return RecoveryAction::ReinitAll;
            case DeviceLostReason::Timeout:
                return RecoveryAction::NoAction;
            default:
                return RecoveryAction::ReinitAll;
        }
    }

    void recordLost(DeviceLostReason reason, VkResult raw, const std::string& ctx = "") {
        std::lock_guard lock(mtx_);
        DeviceLostEvent ev{};
        ev.reason = reason;
        ev.rawResult = raw;
        ev.timestamp = GetTickCount64();
        ev.context = ctx;
        events_.push_back(ev);
    }

    bool canAttemptRecovery() const {
        std::lock_guard lock(mtx_);
        if (events_.size() >= config_.maxRecoveryAttempts) return false;
        if (!events_.empty()) {
            uint64_t elapsed = GetTickCount64() - events_.back().timestamp;
            if (elapsed < config_.recoveryCooldownMs) return false;
        }
        return config_.autoRecover;
    }

    void markRecoveryAttempt(bool success) {
        std::lock_guard lock(mtx_);
        if (!events_.empty()) {
            events_.back().recoveryAttempted = true;
            events_.back().recoverySucceeded = success;
        }
    }

    uint32_t getRecoveryCount() const {
        std::lock_guard lock(mtx_);
        return static_cast<uint32_t>(events_.size());
    }

    std::vector<DeviceLostEvent> getEvents() const {
        std::lock_guard lock(mtx_);
        return events_;
    }

    void setConfig(const DeviceLostRecoveryConfig& cfg) {
        std::lock_guard lock(mtx_);
        config_ = cfg;
    }

    void clear() {
        std::lock_guard lock(mtx_);
        events_.clear();
    }

private:
    mutable std::mutex mtx_;
    std::vector<DeviceLostEvent> events_;
    DeviceLostRecoveryConfig config_;
};

inline VulkanDeviceLostRecovery& GlobalDeviceLostRecovery() {
    static VulkanDeviceLostRecovery inst;
    return inst;
}

}
