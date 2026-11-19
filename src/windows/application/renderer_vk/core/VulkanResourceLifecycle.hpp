#pragma once

#include <cstdint>
#include <mutex>
#include <vector>
#include <string>
#include "vulkan-headers/vulkan.h"

namespace monix::vk {

struct TrackedResource {
    enum class Type : uint8_t {
        Buffer, Image, Sampler, DescriptorPool, DescriptorSet,
        Pipeline, PipelineLayout, RenderPass, Framebuffer,
        CommandPool, CommandBuffer, Fence, Semaphore, Event,
        QueryPool, BufferView, ImageView, ShaderModule, Surface
    };

    uint64_t id = 0;
    Type type = Type::Buffer;
    VkDeviceSize size = 0;
    uint32_t refCount = 0;
    bool markedForDeletion = false;
    bool deletionDeferred = false;
    uint32_t deletionFrame = 0;
    uint32_t minLiveFrames = 2;
    VkResult lastDestroyResult = VK_SUCCESS;
    uint64_t destroyTimestamp = 0;
};

class VulkanResourceLifecycle {
public:
    static constexpr uint32_t kDefaultMinLiveFrames = 2;

    uint64_t trackResource(TrackedResource::Type type, VkDeviceSize size = 0) {
        std::lock_guard lock(mtx_);
        uint64_t id = nextId_++;
        TrackedResource r{};
        r.id = id;
        r.type = type;
        r.size = size;
        r.refCount = 1;
        resources_.push_back(r);
        activeCount_++;
        return id;
    }

    void addRef(uint64_t id) {
        std::lock_guard lock(mtx_);
        for (auto& r : resources_) {
            if (r.id == id) { r.refCount++; break; }
        }
    }

    void release(uint64_t id) {
        std::lock_guard lock(mtx_);
        for (auto& r : resources_) {
            if (r.id == id && r.refCount > 0) {
                r.refCount--;
                break;
            }
        }
    }

    bool canDestroy(uint64_t id, uint32_t currentFrame) const {
        std::lock_guard lock(mtx_);
        for (const auto& r : resources_) {
            if (r.id == id) {
                if (r.refCount > 0) return false;
                if (r.deletionDeferred && (currentFrame - r.deletionFrame) < r.minLiveFrames) return false;
                return true;
            }
        }
        return false;
    }

    void markForDeletion(uint64_t id, uint32_t currentFrame) {
        std::lock_guard lock(mtx_);
        for (auto& r : resources_) {
            if (r.id == id) {
                r.markedForDeletion = true;
                r.deletionDeferred = true;
                r.deletionFrame = currentFrame;
                break;
            }
        }
    }

    void onDeviceLost() {
        std::lock_guard lock(mtx_);
        for (auto& r : resources_) {
            r.lastDestroyResult = VK_ERROR_DEVICE_LOST;
        }
    }

    struct Stats {
        uint32_t activeCount = 0;
        uint32_t deferredCount = 0;
        uint32_t totalCreated = 0;
        uint32_t totalDestroyed = 0;
        uint32_t deviceLostCount = 0;
        VkDeviceSize totalBytes = 0;
    };

    Stats getStats() const {
        std::lock_guard lock(mtx_);
        Stats s;
        s.activeCount = activeCount_;
        s.totalCreated = static_cast<uint32_t>(nextId_ - 1);
        for (const auto& r : resources_) {
            if (r.deletionDeferred) s.deferredCount++;
            s.totalBytes += r.size;
            if (r.lastDestroyResult == VK_ERROR_DEVICE_LOST) s.deviceLostCount++;
        }
        return s;
    }

    void clear() {
        std::lock_guard lock(mtx_);
        resources_.clear();
        activeCount_ = 0;
        nextId_ = 1;
    }

private:
    mutable std::mutex mtx_;
    std::vector<TrackedResource> resources_;
    uint32_t activeCount_ = 0;
    uint64_t nextId_ = 1;
};

inline VulkanResourceLifecycle& GlobalResourceLifecycle() {
    static VulkanResourceLifecycle inst;
    return inst;
}

}
