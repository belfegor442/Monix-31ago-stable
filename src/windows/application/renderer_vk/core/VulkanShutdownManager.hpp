#pragma once

#include <cstdint>
#include <vector>
#include <mutex>
#include "vulkan-headers/vulkan.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace monix::vk {

enum class ShutdownPhase : uint8_t {
    Running = 0,
    Quiesce,
    DrainSubmissions,
    DestroyPipelines,
    DestroyFramebuffers,
    DestroyRenderPasses,
    DestroySamplers,
    DestroyImages,
    DestroyBuffers,
    DestroyDescriptors,
    DestroyCommandBuffers,
    DestroyCommandPools,
    DestroyFences,
    DestroySemaphores,
    DestroyDevice,
    DestroySurface,
    Complete
};

[[maybe_unused]] static const char* ShutdownPhaseName(ShutdownPhase p) {
    switch (p) {
        case ShutdownPhase::Running: return "Running";
        case ShutdownPhase::Quiesce: return "Quiesce";
        case ShutdownPhase::DrainSubmissions: return "DrainSubmissions";
        case ShutdownPhase::DestroyPipelines: return "DestroyPipelines";
        case ShutdownPhase::DestroyFramebuffers: return "DestroyFramebuffers";
        case ShutdownPhase::DestroyRenderPasses: return "DestroyRenderPasses";
        case ShutdownPhase::DestroySamplers: return "DestroySamplers";
        case ShutdownPhase::DestroyImages: return "DestroyImages";
        case ShutdownPhase::DestroyBuffers: return "DestroyBuffers";
        case ShutdownPhase::DestroyDescriptors: return "DestroyDescriptors";
        case ShutdownPhase::DestroyCommandBuffers: return "DestroyCommandBuffers";
        case ShutdownPhase::DestroyCommandPools: return "DestroyCommandPools";
        case ShutdownPhase::DestroyFences: return "DestroyFences";
        case ShutdownPhase::DestroySemaphores: return "DestroySemaphores";
        case ShutdownPhase::DestroyDevice: return "DestroyDevice";
        case ShutdownPhase::DestroySurface: return "DestroySurface";
        case ShutdownPhase::Complete: return "Complete";
        default: return "Unknown";
    }
}

class VulkanShutdownManager {
public:
    bool isRunning() const {
        std::lock_guard lock(mtx_);
        return phase_ != ShutdownPhase::Running &&
               phase_ != ShutdownPhase::Complete;
    }

    bool isComplete() const {
        std::lock_guard lock(mtx_);
        return phase_ == ShutdownPhase::Complete;
    }

    ShutdownPhase currentPhase() const {
        std::lock_guard lock(mtx_);
        return phase_;
    }

    void beginShutdown() {
        std::lock_guard lock(mtx_);
        phase_ = ShutdownPhase::Quiesce;
        quiesceTimeMs_ = GetTickCount64();
        errors_.clear();
    }

    void advancePhase(VkResult result = VK_SUCCESS) {
        std::lock_guard lock(mtx_);
        if (result != VK_SUCCESS) {
            errors_.push_back({phase_, result});
        }
        phase_ = static_cast<ShutdownPhase>(static_cast<uint8_t>(phase_) + 1);
        if (phase_ == ShutdownPhase::Complete) {
            completeTimeMs_ = GetTickCount64();
        }
    }

    void reportError(VkResult result) {
        std::lock_guard lock(mtx_);
        errors_.push_back({phase_, result});
    }

    struct Error {
        ShutdownPhase phase;
        VkResult result;
    };

    std::vector<Error> getErrors() const {
        std::lock_guard lock(mtx_);
        return errors_;
    }

    bool hadErrors() const {
        std::lock_guard lock(mtx_);
        return !errors_.empty();
    }

    uint64_t getDurationMs() const {
        std::lock_guard lock(mtx_);
        if (phase_ == ShutdownPhase::Complete)
            return completeTimeMs_ - quiesceTimeMs_;
        return GetTickCount64() - quiesceTimeMs_;
    }

    void clear() {
        std::lock_guard lock(mtx_);
        phase_ = ShutdownPhase::Running;
        errors_.clear();
    }

private:
    mutable std::mutex mtx_;
    ShutdownPhase phase_ = ShutdownPhase::Running;
    uint64_t quiesceTimeMs_ = 0;
    uint64_t completeTimeMs_ = 0;
    std::vector<Error> errors_;
};

inline VulkanShutdownManager& GlobalShutdownManager() {
    static VulkanShutdownManager inst;
    return inst;
}

}
