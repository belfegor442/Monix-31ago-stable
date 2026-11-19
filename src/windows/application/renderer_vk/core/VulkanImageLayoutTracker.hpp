#pragma once

#include <cstdint>
#include <mutex>
#include <unordered_map>

#include "vulkan-headers/vulkan.h"

namespace monix::vk {

struct ImageLayoutKey {
    VkImage image = VK_NULL_HANDLE;
    uint32_t mipLevel = 0;
    uint32_t arrayLayer = 0;

    bool operator==(const ImageLayoutKey& o) const {
        return image == o.image && mipLevel == o.mipLevel && arrayLayer == o.arrayLayer;
    }
};

struct ImageLayoutKeyHash {
    size_t operator()(const ImageLayoutKey& k) const {
        size_t h = std::hash<uint64_t>()(reinterpret_cast<uint64_t>(k.image));
        h ^= std::hash<uint32_t>()(k.mipLevel) << 1;
        h ^= std::hash<uint32_t>()(k.arrayLayer) << 2;
        return h;
    }
};

struct ImageLayoutRecord {
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
    uint32_t lastFrameIndex = 0;
    bool valid = false;
};

class VulkanImageLayoutTracker {
public:
    void updateLayout(VkImage image, uint32_t mipLevel, uint32_t arrayLayer,
                      VkImageLayout newLayout, uint32_t frameIndex) {
        std::lock_guard lock(mtx_);
        ImageLayoutKey key{image, mipLevel, arrayLayer};
        auto& rec = layouts_[key];
        rec.layout = newLayout;
        rec.lastFrameIndex = frameIndex;
        rec.valid = true;
    }

    VkImageLayout getLayout(VkImage image, uint32_t mipLevel = 0, uint32_t arrayLayer = 0) const {
        std::lock_guard lock(mtx_);
        ImageLayoutKey key{image, mipLevel, arrayLayer};
        auto it = layouts_.find(key);
        if (it != layouts_.end() && it->second.valid) return it->second.layout;
        return VK_IMAGE_LAYOUT_UNDEFINED;
    }

    bool hasLayout(VkImage image, uint32_t mipLevel = 0, uint32_t arrayLayer = 0) const {
        std::lock_guard lock(mtx_);
        ImageLayoutKey key{image, mipLevel, arrayLayer};
        auto it = layouts_.find(key);
        return it != layouts_.end() && it->second.valid;
    }

    void removeImage(VkImage image) {
        std::lock_guard lock(mtx_);
        for (auto it = layouts_.begin(); it != layouts_.end(); ) {
            if (it->first.image == image) it = layouts_.erase(it);
            else ++it;
        }
    }

    void clear() {
        std::lock_guard lock(mtx_);
        layouts_.clear();
    }

    size_t trackedCount() const {
        std::lock_guard lock(mtx_);
        return layouts_.size();
    }

private:
    mutable std::mutex mtx_;
    std::unordered_map<ImageLayoutKey, ImageLayoutRecord, ImageLayoutKeyHash> layouts_;
};

inline VulkanImageLayoutTracker& GlobalImageLayoutTracker() {
    static VulkanImageLayoutTracker tracker;
    return tracker;
}

}
