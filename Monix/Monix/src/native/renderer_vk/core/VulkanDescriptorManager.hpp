#pragma once

#include <cstdint>
#include <mutex>
#include <vector>
#include <unordered_map>
#include "vulkan-headers/vulkan.h"

namespace monix::vk {

struct DescriptorSetRecord {
    VkDescriptorSet set = VK_NULL_HANDLE;
    VkDescriptorSetLayout layout = VK_NULL_HANDLE;
    uint32_t bindingCount = 0;
    bool inUse = false;
    uint32_t frameIndex = 0;
    uint64_t version = 0;
};

struct DescriptorPoolRecord {
    VkDescriptorPool pool = VK_NULL_HANDLE;
    uint32_t maxSets = 0;
    uint32_t usedSets = 0;
    bool full = false;
    uint64_t generation = 0;
};

struct DescriptorBindingInfo {
    uint32_t binding = 0;
    VkDescriptorType type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    uint32_t descriptorCount = 1;
    VkShaderStageFlags stageFlags = 0;
};

class VulkanDescriptorManager {
public:
    static constexpr uint32_t kDefaultPoolSize = 64;
    static constexpr uint32_t kMaxBindings = 16;

    struct Stats {
        uint32_t totalPools = 0;
        uint32_t activePools = 0;
        uint32_t totalSets = 0;
        uint32_t activeSets = 0;
        uint64_t totalVersions = 0;
    };

    VkDescriptorPool createPool(VkDevice device, uint32_t maxSets) {
        VkDescriptorPoolSize poolSizes[] = {
            { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, maxSets * 4 },
            { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, maxSets * 4 },
            { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, maxSets },
        };

        VkDescriptorPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
        poolInfo.maxSets = maxSets;
        poolInfo.poolSizeCount = 3;
        poolInfo.pPoolSizes = poolSizes;

        VkDescriptorPool pool = VK_NULL_HANDLE;
        auto pfnCreate = reinterpret_cast<PFN_vkCreateDescriptorPool>(
            reinterpret_cast<void*>(device));
        VkResult result = pfnCreate(device, &poolInfo, nullptr, &pool);

        std::lock_guard lock(mtx_);
        if (result == VK_SUCCESS && pool) {
            DescriptorPoolRecord rec{};
            rec.pool = pool;
            rec.maxSets = maxSets;
            rec.generation = nextGeneration_++;
            pools_.push_back(rec);
            stats_.totalPools++;
            stats_.activePools++;
        }
        return pool;
    }

    void destroyAllPools(VkDevice device) {
        std::lock_guard lock(mtx_);
        auto pfnDestroy = reinterpret_cast<PFN_vkDestroyDescriptorPool>(
            reinterpret_cast<void*>(device));
        for (auto& pool : pools_) {
            if (pool.pool) {
                pfnDestroy(device, pool.pool, nullptr);
            }
        }
        pools_.clear();
        sets_.clear();
        stats_ = {};
    }

    VkDescriptorSet allocateSet(VkDevice device, VkDescriptorPool pool,
                                VkDescriptorSetLayout layout) {
        VkDescriptorSetAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        allocInfo.descriptorPool = pool;
        allocInfo.descriptorSetCount = 1;
        allocInfo.pSetLayouts = &layout;

        VkDescriptorSet set = VK_NULL_HANDLE;
        auto pfnAlloc = reinterpret_cast<PFN_vkAllocateDescriptorSets>(
            reinterpret_cast<void*>(device));
        VkResult result = pfnAlloc(device, &allocInfo, &set);

        if (result == VK_ERROR_FRAGMENTED_POOL) {
            recreatePool(device, pool);
            result = pfnAlloc(device, &allocInfo, &set);
        }

        std::lock_guard lock(mtx_);
        if (result == VK_SUCCESS && set) {
            DescriptorSetRecord rec{};
            rec.set = set;
            rec.layout = layout;
            rec.inUse = true;
            rec.version = nextVersion_++;
            sets_[reinterpret_cast<uint64_t>(set)] = rec;
            stats_.totalSets++;
            stats_.activeSets++;
            stats_.totalVersions = nextVersion_;
        }
        return set;
    }

    void freeSet(VkDevice device, VkDescriptorSet set) {
        std::lock_guard lock(mtx_);
        auto it = sets_.find(reinterpret_cast<uint64_t>(set));
        if (it != sets_.end() && it->second.inUse) {
            it->second.inUse = false;
            if (stats_.activeSets > 0) stats_.activeSets--;
        }
    }

    Stats getStats() const {
        std::lock_guard lock(mtx_);
        return stats_;
    }

    uint64_t getSetVersion(VkDescriptorSet set) const {
        std::lock_guard lock(mtx_);
        auto it = sets_.find(reinterpret_cast<uint64_t>(set));
        if (it != sets_.end()) return it->second.version;
        return 0;
    }

    void clear() {
        std::lock_guard lock(mtx_);
        sets_.clear();
        pools_.clear();
        stats_ = {};
        nextVersion_ = 1;
        nextGeneration_ = 1;
    }

private:
    void recreatePool(VkDevice device, VkDescriptorPool oldPool) {
        for (auto& pool : pools_) {
            if (pool.pool == oldPool) {
                auto pfnDestroy = reinterpret_cast<PFN_vkDestroyDescriptorPool>(
                    reinterpret_cast<void*>(device));
                pfnDestroy(device, oldPool, nullptr);
                pool.pool = VK_NULL_HANDLE;
                pool.full = true;
                stats_.activePools--;
                break;
            }
        }
    }

    mutable std::mutex mtx_;
    std::vector<DescriptorPoolRecord> pools_;
    std::unordered_map<uint64_t, DescriptorSetRecord> sets_;
    Stats stats_{};
    uint64_t nextVersion_ = 1;
    uint64_t nextGeneration_ = 1;
};

inline VulkanDescriptorManager& GlobalDescriptorManager() {
    static VulkanDescriptorManager manager;
    return manager;
}

}
