#pragma once

#include <cstdint>
#include <mutex>
#include <array>

#include "vulkan-headers/vulkan.h"

namespace monix::vk {

struct MemoryAlloc {
    VkDeviceSize bytes = 0;
    uint32_t count = 0;
};

class VkMemoryStats {
public:
    void onAllocate(VkDeviceMemory mem, VkDeviceSize size, uint32_t typeIndex) {
        std::lock_guard lock(mtx_);
        totalBytes_ += size;
        totalAllocs_++;
        perType_[typeIndex].bytes += size;
        perType_[typeIndex].count++;
    }

    void onFree(VkDeviceMemory mem, VkDeviceSize size, uint32_t typeIndex) {
        std::lock_guard lock(mtx_);
        if (totalBytes_ >= size) totalBytes_ -= size;
        else totalBytes_ = 0;
        if (totalAllocs_ > 0) totalAllocs_--;
        if (perType_[typeIndex].bytes >= size) perType_[typeIndex].bytes -= size;
        else perType_[typeIndex].bytes = 0;
        if (perType_[typeIndex].count > 0) perType_[typeIndex].count--;
    }

    VkDeviceSize totalBytes() const {
        std::lock_guard lock(mtx_);
        return totalBytes_;
    }

    uint32_t totalAllocations() const {
        std::lock_guard lock(mtx_);
        return totalAllocs_;
    }

    MemoryAlloc perType(uint32_t idx) const {
        std::lock_guard lock(mtx_);
        if (idx < perType_.size()) return perType_[idx];
        return {};
    }

    void reset() {
        std::lock_guard lock(mtx_);
        totalBytes_ = 0;
        totalAllocs_ = 0;
        perType_ = {};
    }

private:
    mutable std::mutex mtx_;
    VkDeviceSize totalBytes_ = 0;
    uint32_t totalAllocs_ = 0;
    std::array<MemoryAlloc, 64> perType_ = {};
};

inline VkMemoryStats& GlobalMemoryStats() {
    static VkMemoryStats stats;
    return stats;
}

}
