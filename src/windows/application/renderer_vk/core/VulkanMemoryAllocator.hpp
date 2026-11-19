#pragma once

#include <cstdint>
#include <mutex>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include "vulkan-headers/vulkan.h"
#include "renderer_vk/vk/vk_globals.hpp"

namespace monix::vk {

struct AllocationRecord {
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkDeviceSize offset = 0;
    VkDeviceSize size = 0;
    uint32_t memoryTypeIndex = 0;
    bool mapped = false;
    bool free = true;
};

struct MemoryBlock {
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkDeviceSize totalSize = 0;
    VkDeviceSize usedSize = 0;
    uint32_t memoryTypeIndex = 0;
    void* mappedPtr = nullptr;
    std::vector<AllocationRecord> allocations;
};

class VulkanMemoryAllocator {
public:
    struct Stats {
        uint64_t totalAllocated = 0;
        uint64_t totalUsed = 0;
        uint64_t blockCount = 0;
        uint64_t allocationCount = 0;
        uint64_t fragmentationBytes = 0;
    };

    void init(VkDevice device, uint64_t minBlockSize = 256ULL * 1024 * 1024) {
        std::lock_guard lock(mtx_);
        device_ = device;
        minBlockSize_ = minBlockSize;
    }

    void shutdown() {
        std::lock_guard lock(mtx_);
        blocks_.clear();
        allocationMap_.clear();
        stats_ = {};
    }

    bool allocate(VkDeviceSize size, VkDeviceSize alignment,
                  uint32_t memoryTypeIndex, AllocationRecord* outAlloc) {
        std::lock_guard lock(mtx_);
        if (!outAlloc || size == 0) return false;

        VkDeviceSize alignedOffset = 0;
        MemoryBlock* block = findBlock(size, alignment, memoryTypeIndex, alignedOffset);
        if (!block) {
            block = createBlock(size, memoryTypeIndex);
            if (!block) return false;
            alignedOffset = 0;
        }

        AllocationRecord alloc{};
        alloc.memory = block->memory;
        alloc.offset = alignedOffset;
        alloc.size = size;
        alloc.memoryTypeIndex = memoryTypeIndex;
        alloc.free = false;
        alloc.mapped = (block->mappedPtr != nullptr);

        block->allocations.push_back(alloc);
        block->usedSize += size;

        allocationMap_[alloc.memory] = &block->allocations.back();
        stats_.totalUsed += size;
        stats_.allocationCount++;

        *outAlloc = alloc;
        return true;
    }

    void free(const AllocationRecord& alloc) {
        std::lock_guard lock(mtx_);
        if (alloc.memory == VK_NULL_HANDLE || alloc.free) return;

        for (auto& block : blocks_) {
            if (block.memory == alloc.memory) {
                block.usedSize -= alloc.size;
                for (auto& a : block.allocations) {
                    if (a.offset == alloc.offset && a.size == alloc.size && !a.free) {
                        a.free = true;
                        stats_.totalUsed -= alloc.size;
                        stats_.allocationCount--;
                        break;
                    }
                }
                break;
            }
        }
    }

    Stats getStats() const {
        std::lock_guard lock(mtx_);
        return stats_;
    }

    void defragment() {
        std::lock_guard lock(mtx_);
        for (auto& block : blocks_) {
            size_t writeIdx = 0;
            for (size_t readIdx = 0; readIdx < block.allocations.size(); readIdx++) {
                if (!block.allocations[readIdx].free) {
                    if (writeIdx != readIdx) {
                        block.allocations[writeIdx] = block.allocations[readIdx];
                    }
                    writeIdx++;
                }
            }
            block.allocations.resize(writeIdx);
        }
    }

private:
    MemoryBlock* findBlock(VkDeviceSize size, VkDeviceSize alignment,
                           uint32_t memoryTypeIndex, VkDeviceSize& outOffset) {
        for (auto& block : blocks_) {
            if (block.memoryTypeIndex != memoryTypeIndex) continue;
            VkDeviceSize alignedUsed = (block.usedSize + alignment - 1) & ~(alignment - 1);
            if (alignedUsed + size <= block.totalSize) {
                outOffset = alignedUsed;
                return &block;
            }
        }
        return nullptr;
    }

    MemoryBlock* createBlock(VkDeviceSize minSize, uint32_t memoryTypeIndex) {
        VkDeviceSize blockSize = (minSize > minBlockSize_) ? minSize : minBlockSize_;
        VkMemoryAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocInfo.allocationSize = blockSize;
        allocInfo.memoryTypeIndex = memoryTypeIndex;

        MemoryBlock block{};
        VkResult vr = vkAllocateMemory(device_, &allocInfo, nullptr, &block.memory);
        if (vr != VK_SUCCESS || block.memory == VK_NULL_HANDLE) return nullptr;

        block.totalSize = blockSize;
        block.memoryTypeIndex = memoryTypeIndex;

        blocks_.push_back(block);
        stats_.totalAllocated += blockSize;
        stats_.blockCount++;
        return &blocks_.back();
    }

    mutable std::mutex mtx_;
    VkDevice device_ = VK_NULL_HANDLE;
    uint64_t minBlockSize_ = 256ULL * 1024 * 1024;
    std::vector<MemoryBlock> blocks_;
    std::unordered_map<VkDeviceMemory, AllocationRecord*> allocationMap_;
    Stats stats_{};

    VkResult vkAllocateMemory(VkDevice device, const VkMemoryAllocateInfo* pAllocateInfo,
                               const VkAllocationCallbacks* pAllocator, VkDeviceMemory* pMemory) {
        if (!pfn_vkAllocateMemory) return VK_ERROR_OUT_OF_DEVICE_MEMORY;
        return pfn_vkAllocateMemory(device, pAllocateInfo, pAllocator, pMemory);
    }
};

inline VulkanMemoryAllocator& GlobalMemoryAllocator() {
    static VulkanMemoryAllocator allocator;
    return allocator;
}

}
