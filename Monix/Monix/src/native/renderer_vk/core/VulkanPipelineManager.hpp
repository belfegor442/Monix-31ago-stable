#pragma once

#include <cstdint>
#include <mutex>
#include <vector>
#include <unordered_map>
#include <functional>
#include "vulkan-headers/vulkan.h"

namespace monix::vk {

struct PipelineKey {
    uint64_t hash = 0;

    bool operator==(const PipelineKey& o) const { return hash == o.hash; }
};

struct PipelineKeyHash {
    size_t operator()(const PipelineKey& k) const { return std::hash<uint64_t>()(k.hash); }
};

struct PipelineRecord {
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    PipelineKey key{};
    bool valid = false;
    uint32_t frameIndex = 0;
    uint64_t version = 0;
    uint32_t useCount = 0;
};

struct ShaderModuleRecord {
    VkShaderModule module = VK_NULL_HANDLE;
    uint32_t* code = nullptr;
    uint32_t codeSize = 0;
    VkShaderStageFlagBits stage = VK_SHADER_STAGE_VERTEX_BIT;
    bool valid = false;
};

class VulkanPipelineManager {
public:
    static constexpr uint32_t kMaxPipelines = 128;
    static constexpr uint32_t kMaxShaderModules = 64;

    struct Stats {
        uint32_t totalPipelines = 0;
        uint32_t activePipelines = 0;
        uint32_t totalShaderModules = 0;
        uint32_t cacheHits = 0;
        uint32_t cacheMisses = 0;
        uint64_t totalVersions = 0;
    };

    PipelineKey makeKey(const VkGraphicsPipelineCreateInfo* info) const {
        PipelineKey key{};
        size_t h = 0;
        if (info->pStages) {
            for (uint32_t i = 0; i < info->stageCount; i++) {
                h ^= std::hash<uint32_t>()(info->pStages[i].stage) << i;
                h ^= std::hash<uint64_t>()(reinterpret_cast<uint64_t>(info->pStages[i].module)) << (i + 32);
            }
        }
        h ^= std::hash<uint64_t>()(reinterpret_cast<uint64_t>(info->layout));
        h ^= std::hash<uint32_t>()(info->renderPass ? 1 : 0);
        key.hash = h;
        return key;
    }

    VkPipeline findPipeline(const PipelineKey& key) {
        std::lock_guard lock(mtx_);
        auto it = pipelines_.find(key.hash);
        if (it != pipelines_.end() && it->second.valid) {
            it->second.useCount++;
            stats_.cacheHits++;
            return it->second.pipeline;
        }
        stats_.cacheMisses++;
        return VK_NULL_HANDLE;
    }

    void registerPipeline(const PipelineKey& key, VkPipeline pipeline,
                          VkPipelineLayout layout, uint32_t frameIndex) {
        std::lock_guard lock(mtx_);
        PipelineRecord rec{};
        rec.pipeline = pipeline;
        rec.layout = layout;
        rec.key = key;
        rec.valid = true;
        rec.frameIndex = frameIndex;
        rec.version = nextVersion_++;
        rec.useCount = 1;
        pipelines_[key.hash] = rec;
        stats_.totalPipelines++;
        stats_.activePipelines++;
        stats_.totalVersions = nextVersion_;
    }

    void destroyPipeline(VkDevice device, const PipelineKey& key) {
        std::lock_guard lock(mtx_);
        auto it = pipelines_.find(key.hash);
        if (it != pipelines_.end() && it->second.valid) {
            auto pfnDestroy = reinterpret_cast<PFN_vkDestroyPipeline>(
                reinterpret_cast<void*>(device));
            pfnDestroy(device, it->second.pipeline, nullptr);
            it->second.valid = false;
            if (stats_.activePipelines > 0) stats_.activePipelines--;
        }
    }

    VkShaderModule createShaderModule(VkDevice device, const uint32_t* code,
                                       uint32_t codeSize, VkShaderStageFlagBits stage) {
        VkShaderModuleCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        createInfo.codeSize = codeSize;
        createInfo.pCode = code;

        VkShaderModule module = VK_NULL_HANDLE;
        auto pfnCreate = reinterpret_cast<PFN_vkCreateShaderModule>(
            reinterpret_cast<void*>(device));
        VkResult result = pfnCreate(device, &createInfo, nullptr, &module);

        if (result == VK_SUCCESS && module) {
            std::lock_guard lock(mtx_);
            ShaderModuleRecord rec{};
            rec.module = module;
            rec.code = const_cast<uint32_t*>(code);
            rec.codeSize = codeSize;
            rec.stage = stage;
            rec.valid = true;
            shaderModules_[reinterpret_cast<uint64_t>(module)] = rec;
            stats_.totalShaderModules++;
        }
        return module;
    }

    void destroyShaderModule(VkDevice device, VkShaderModule module) {
        std::lock_guard lock(mtx_);
        auto it = shaderModules_.find(reinterpret_cast<uint64_t>(module));
        if (it != shaderModules_.end() && it->second.valid) {
            auto pfnDestroy = reinterpret_cast<PFN_vkDestroyShaderModule>(
                reinterpret_cast<void*>(device));
            pfnDestroy(device, module, nullptr);
            it->second.valid = false;
            if (stats_.totalShaderModules > 0) stats_.totalShaderModules--;
        }
    }

    Stats getStats() const {
        std::lock_guard lock(mtx_);
        return stats_;
    }

    void clear() {
        std::lock_guard lock(mtx_);
        pipelines_.clear();
        shaderModules_.clear();
        stats_ = {};
        nextVersion_ = 1;
    }

private:
    mutable std::mutex mtx_;
    std::unordered_map<uint64_t, PipelineRecord> pipelines_;
    std::unordered_map<uint64_t, ShaderModuleRecord> shaderModules_;
    Stats stats_{};
    uint64_t nextVersion_ = 1;
};

inline VulkanPipelineManager& GlobalPipelineManager() {
    static VulkanPipelineManager manager;
    return manager;
}

}
