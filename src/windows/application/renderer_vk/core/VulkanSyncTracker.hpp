#pragma once

#include <cstdint>
#include <mutex>
#include <array>
#include <string>
#include <vector>

#include "vulkan-headers/vulkan.h"

namespace monix::vk {

enum class SyncObjectType : uint8_t {
    Semaphore,
    Fence
};

enum class SyncObjectState : uint8_t {
    Uninitialized,
    Created,
    Signaled,
    Waited,
    Reset,
    Error
};

inline const char* SyncObjectStateName(SyncObjectState s) {
    switch (s) {
        case SyncObjectState::Uninitialized: return "Uninitialized";
        case SyncObjectState::Created:       return "Created";
        case SyncObjectState::Signaled:      return "Signaled";
        case SyncObjectState::Waited:        return "Waited";
        case SyncObjectState::Reset:         return "Reset";
        case SyncObjectState::Error:         return "Error";
        default:                             return "Unknown";
    }
}

struct SyncObjectRecord {
    SyncObjectType type = SyncObjectType::Semaphore;
    uint64_t handle = 0;
    SyncObjectState state = SyncObjectState::Uninitialized;
    uint32_t frameIndex = 0;
    std::string debugName;
    bool alive = false;
};

class VulkanSyncTracker {
public:
    void trackSemaphore(uint64_t handle, uint32_t frameIndex, const char* name = "") {
        std::lock_guard lock(mtx_);
        SyncObjectRecord rec{};
        rec.type = SyncObjectType::Semaphore;
        rec.handle = handle;
        rec.state = SyncObjectState::Created;
        rec.frameIndex = frameIndex;
        rec.debugName = name ? name : "";
        rec.alive = true;
        objects_[handle] = rec;
        aliveSemaphores_++;
    }

    void trackFence(uint64_t handle, uint32_t frameIndex, const char* name = "") {
        std::lock_guard lock(mtx_);
        SyncObjectRecord rec{};
        rec.type = SyncObjectType::Fence;
        rec.handle = handle;
        rec.state = SyncObjectState::Signaled;
        rec.frameIndex = frameIndex;
        rec.debugName = name ? name : "";
        rec.alive = true;
        objects_[handle] = rec;
        aliveFences_++;
    }

    void untrack(uint64_t handle) {
        std::lock_guard lock(mtx_);
        auto it = objects_.find(handle);
        if (it == objects_.end()) return;
        if (it->second.type == SyncObjectType::Semaphore && aliveSemaphores_ > 0) aliveSemaphores_--;
        else if (it->second.type == SyncObjectType::Fence && aliveFences_ > 0) aliveFences_--;
        it->second.alive = false;
        it->second.state = SyncObjectState::Uninitialized;
    }

    void onSemaphoreSignaled(uint64_t handle) {
        std::lock_guard lock(mtx_);
        auto it = objects_.find(handle);
        if (it != objects_.end()) it->second.state = SyncObjectState::Signaled;
    }

    void onSemaphoreWaited(uint64_t handle) {
        std::lock_guard lock(mtx_);
        auto it = objects_.find(handle);
        if (it != objects_.end()) it->second.state = SyncObjectState::Waited;
    }

    void onFenceReset(uint64_t handle) {
        std::lock_guard lock(mtx_);
        auto it = objects_.find(handle);
        if (it != objects_.end()) it->second.state = SyncObjectState::Reset;
    }

    void onFenceSignaled(uint64_t handle) {
        std::lock_guard lock(mtx_);
        auto it = objects_.find(handle);
        if (it != objects_.end()) it->second.state = SyncObjectState::Signaled;
    }

    uint32_t aliveSemaphores() const { std::lock_guard lock(mtx_); return aliveSemaphores_; }
    uint32_t aliveFences() const { std::lock_guard lock(mtx_); return aliveFences_; }

    struct SyncLeakReport {
        SyncObjectType type;
        uint64_t handle;
        SyncObjectState state;
        uint32_t frameIndex;
        std::string debugName;
    };

    std::vector<SyncLeakReport> leakReport() const {
        std::lock_guard lock(mtx_);
        std::vector<SyncLeakReport> leaks;
        for (auto& [handle, rec] : objects_) {
            if (rec.alive) {
                leaks.push_back({rec.type, handle, rec.state, rec.frameIndex, rec.debugName});
            }
        }
        return leaks;
    }

    void clear() {
        std::lock_guard lock(mtx_);
        objects_.clear();
        aliveSemaphores_ = 0;
        aliveFences_ = 0;
    }

private:
    mutable std::mutex mtx_;
    std::unordered_map<uint64_t, SyncObjectRecord> objects_;
    uint32_t aliveSemaphores_ = 0;
    uint32_t aliveFences_ = 0;
};

inline VulkanSyncTracker& GlobalSyncTracker() {
    static VulkanSyncTracker tracker;
    return tracker;
}

}
