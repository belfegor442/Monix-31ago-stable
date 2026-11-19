#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>

#include "vulkan-headers/vulkan.h"

namespace monix::vk {

enum class VulkanResourceType : uint8_t {
    Instance, Surface, PhysicalDevice, Device,
    Queue, CommandPool, CommandBuffer,
    Buffer, DeviceMemory, Image, ImageView, Sampler,
    SwapchainKHR, Semaphore, Fence,
    DescriptorPool, DescriptorSet, DescriptorSetLayout,
    PipelineLayout, Pipeline, ShaderModule,
    RenderPass, Framebuffer, Event, QueryPool,
    PipelineCache, DescriptorUpdateTemplate,
    SamplerYcbcrConversion, PrivateDataSampler,
    accelerationStructureKHR, accelerationStructureNV,
    DebugUtilsMessengerEXT, DebugReportCallbackEXT,
    Unknown
};

inline const char* VulkanResourceTypeName(VulkanResourceType t) {
    switch (t) {
        case VulkanResourceType::Instance: return "Instance";
        case VulkanResourceType::Surface: return "Surface";
        case VulkanResourceType::PhysicalDevice: return "PhysicalDevice";
        case VulkanResourceType::Device: return "Device";
        case VulkanResourceType::Queue: return "Queue";
        case VulkanResourceType::CommandPool: return "CommandPool";
        case VulkanResourceType::CommandBuffer: return "CommandBuffer";
        case VulkanResourceType::Buffer: return "Buffer";
        case VulkanResourceType::DeviceMemory: return "DeviceMemory";
        case VulkanResourceType::Image: return "Image";
        case VulkanResourceType::ImageView: return "ImageView";
        case VulkanResourceType::Sampler: return "Sampler";
        case VulkanResourceType::SwapchainKHR: return "SwapchainKHR";
        case VulkanResourceType::Semaphore: return "Semaphore";
        case VulkanResourceType::Fence: return "Fence";
        case VulkanResourceType::DescriptorPool: return "DescriptorPool";
        case VulkanResourceType::DescriptorSet: return "DescriptorSet";
        case VulkanResourceType::DescriptorSetLayout: return "DescriptorSetLayout";
        case VulkanResourceType::PipelineLayout: return "PipelineLayout";
        case VulkanResourceType::Pipeline: return "Pipeline";
        case VulkanResourceType::ShaderModule: return "ShaderModule";
        case VulkanResourceType::RenderPass: return "RenderPass";
        case VulkanResourceType::Framebuffer: return "Framebuffer";
        case VulkanResourceType::Event: return "Event";
        case VulkanResourceType::QueryPool: return "QueryPool";
        case VulkanResourceType::PipelineCache: return "PipelineCache";
        case VulkanResourceType::DescriptorUpdateTemplate: return "DescriptorUpdateTemplate";
        case VulkanResourceType::SamplerYcbcrConversion: return "SamplerYcbcrConversion";
        case VulkanResourceType::PrivateDataSampler: return "PrivateDataSampler";
        case VulkanResourceType::accelerationStructureKHR: return "AccelerationStructureKHR";
        case VulkanResourceType::accelerationStructureNV: return "AccelerationStructureNV";
        case VulkanResourceType::DebugUtilsMessengerEXT: return "DebugUtilsMessengerEXT";
        case VulkanResourceType::DebugReportCallbackEXT: return "DebugReportCallbackEXT";
        default: return "Unknown";
    }
}

struct VulkanResourceRecord {
    VulkanResourceType type = VulkanResourceType::Unknown;
    uint64_t handle = 0;
    std::string debugName;
    uint64_t createdAtNs = 0;
    uint64_t destroyedAtNs = 0;
    bool alive = true;
    bool markedForDestruction = false;
};

class VulkanResourceTracker {
public:
    void track(VulkanResourceType type, uint64_t handle, const char* name = "", uint64_t tsNs = 0) {
        std::lock_guard lock(mtx_);
        VulkanResourceRecord rec{};
        rec.type = type;
        rec.handle = handle;
        rec.debugName = name ? name : "";
        rec.createdAtNs = tsNs;
        rec.alive = true;
        resources_[handle] = rec;
        aliveCount_[static_cast<uint8_t>(type)]++;
        totalCount_[static_cast<uint8_t>(type)]++;
    }

    void untrack(uint64_t handle, uint64_t tsNs = 0) {
        std::lock_guard lock(mtx_);
        auto it = resources_.find(handle);
        if (it == resources_.end()) return;
        if (!it->second.alive) return;
        it->second.alive = false;
        it->second.destroyedAtNs = tsNs;
        aliveCount_[static_cast<uint8_t>(it->second.type)]--;
    }

    bool isAlive(uint64_t handle) const {
        std::lock_guard lock(mtx_);
        auto it = resources_.find(handle);
        return it != resources_.end() && it->second.alive;
    }

    bool exists(uint64_t handle) const {
        std::lock_guard lock(mtx_);
        return resources_.find(handle) != resources_.end();
    }

    void markForDestruction(uint64_t handle) {
        std::lock_guard lock(mtx_);
        auto it = resources_.find(handle);
        if (it != resources_.end()) it->second.markedForDestruction = true;
    }

    uint32_t aliveOfType(VulkanResourceType type) const {
        std::lock_guard lock(mtx_);
        return aliveCount_[static_cast<uint8_t>(type)];
    }

    uint32_t totalCreatedOfType(VulkanResourceType type) const {
        std::lock_guard lock(mtx_);
        return totalCount_[static_cast<uint8_t>(type)];
    }

    uint32_t totalAlive() const {
        std::lock_guard lock(mtx_);
        uint32_t total = 0;
        for (auto& c : aliveCount_) total += c;
        return total;
    }

    struct LeakReport {
        VulkanResourceType type;
        uint64_t handle;
        std::string debugName;
    };

    std::vector<LeakReport> leakReport() const {
        std::lock_guard lock(mtx_);
        std::vector<LeakReport> leaks;
        for (const auto& [handle, rec] : resources_) {
            if (rec.alive) {
                leaks.push_back({rec.type, handle, rec.debugName});
            }
        }
        return leaks;
    }

    void clear() {
        std::lock_guard lock(mtx_);
        resources_.clear();
        for (auto& c : aliveCount_) c = 0;
        for (auto& c : totalCount_) c = 0;
    }

    size_t trackedCount() const {
        std::lock_guard lock(mtx_);
        return resources_.size();
    }

private:
    mutable std::mutex mtx_;
    std::unordered_map<uint64_t, VulkanResourceRecord> resources_;
    uint32_t aliveCount_[64] = {};
    uint32_t totalCount_[64] = {};
};

inline VulkanResourceTracker& GlobalResourceTracker() {
    static VulkanResourceTracker tracker;
    return tracker;
}

}
