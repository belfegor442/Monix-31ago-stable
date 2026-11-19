#pragma once

#include <cstdint>
#include <mutex>
#include <unordered_map>
#include <vector>
#include "vulkan-headers/vulkan.h"

namespace monix::vk {

enum class QueueOwnership : uint8_t {
    Undefined,
    GraphicsFamily,
    PresentFamily,
    TransferFamily,
    ComputeFamily,
    Shared
};

struct ImageOwnershipRecord {
    VkImage image = VK_NULL_HANDLE;
    QueueOwnership currentOwner = QueueOwnership::Undefined;
    QueueOwnership pendingOwner = QueueOwnership::Undefined;
    VkImageLayout currentLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    uint32_t lastFrameIndex = 0;
    uint32_t transitionCount = 0;
    bool pendingRelease = false;
};

struct DependencyEdge {
    uint32_t fromPass = 0;
    uint32_t toPass = 0;
    VkImage image = VK_NULL_HANDLE;
    VkPipelineStageFlags srcStage = 0;
    VkPipelineStageFlags dstStage = 0;
    VkAccessFlags srcAccess = 0;
    VkAccessFlags dstAccess = 0;
};

class VulkanQueueOwnershipTracker {
public:
    void trackImage(VkImage image, QueueOwnership initialOwner) {
        std::lock_guard lock(mtx_);
        ImageOwnershipRecord rec{};
        rec.image = image;
        rec.currentOwner = initialOwner;
        rec.pendingOwner = initialOwner;
        records_[reinterpret_cast<uint64_t>(image)] = rec;
    }

    void untrackImage(VkImage image) {
        std::lock_guard lock(mtx_);
        records_.erase(reinterpret_cast<uint64_t>(image));
    }

    QueueOwnership getOwner(VkImage image) const {
        std::lock_guard lock(mtx_);
        auto it = records_.find(reinterpret_cast<uint64_t>(image));
        if (it != records_.end()) return it->second.currentOwner;
        return QueueOwnership::Undefined;
    }

    void onOwnershipTransfer(VkImage image, QueueOwnership newOwner, uint32_t frameIndex) {
        std::lock_guard lock(mtx_);
        auto it = records_.find(reinterpret_cast<uint64_t>(image));
        if (it != records_.end()) {
            it->second.currentOwner = newOwner;
            it->second.pendingOwner = newOwner;
            it->second.lastFrameIndex = frameIndex;
            it->second.transitionCount++;
            it->second.pendingRelease = false;
        }
    }

    void requestRelease(VkImage image) {
        std::lock_guard lock(mtx_);
        auto it = records_.find(reinterpret_cast<uint64_t>(image));
        if (it != records_.end()) {
            it->second.pendingRelease = true;
            it->second.pendingOwner = QueueOwnership::Undefined;
        }
    }

    bool needsAcquire(VkImage image, QueueOwnership targetOwner) const {
        std::lock_guard lock(mtx_);
        auto it = records_.find(reinterpret_cast<uint64_t>(image));
        if (it == records_.end()) return true;
        return it->second.currentOwner != targetOwner && it->second.pendingRelease;
    }

    struct OwnershipTransitionNeeded {
        VkImage image;
        QueueOwnership from;
        QueueOwnership to;
    };

    std::vector<OwnershipTransitionNeeded> getPendingTransitions() const {
        std::lock_guard lock(mtx_);
        std::vector<OwnershipTransitionNeeded> result;
        for (auto& [handle, rec] : records_) {
            if (rec.pendingRelease && rec.currentOwner != QueueOwnership::Undefined) {
                result.push_back({rec.image, rec.currentOwner, rec.pendingOwner});
            }
        }
        return result;
    }

    void addDependency(const DependencyEdge& edge) {
        std::lock_guard lock(mtx_);
        dependencies_.push_back(edge);
    }

    const std::vector<DependencyEdge>& getDependencies() const {
        std::lock_guard lock(mtx_);
        return dependencies_;
    }

    void clearFrame() {
        std::lock_guard lock(mtx_);
        dependencies_.clear();
    }

    void clear() {
        std::lock_guard lock(mtx_);
        records_.clear();
        dependencies_.clear();
    }

private:
    mutable std::mutex mtx_;
    std::unordered_map<uint64_t, ImageOwnershipRecord> records_;
    std::vector<DependencyEdge> dependencies_;
};

inline VulkanQueueOwnershipTracker& GlobalQueueOwnershipTracker() {
    static VulkanQueueOwnershipTracker tracker;
    return tracker;
}

}
