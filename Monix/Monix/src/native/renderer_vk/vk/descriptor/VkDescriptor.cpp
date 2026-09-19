#include "vk/descriptor/VkDescriptor.hpp"
#include "vulkan_renderer.h"
#include "vk/vk_globals.hpp"
#include "renderer_vk/core/VkResultClassifier.hpp"
#include "renderer_vk/core/VulkanErrorLog.hpp"
#include "renderer_vk/core/VulkanResourceTracker.hpp"
#include "renderer_vk/core/VulkanDescriptorManager.hpp"

struct VkCtx { VulkanRenderer& r; };

static monix::vk::VulkanErrorLog& vkLog() { return monix::vk::GlobalVulkanErrorLog(); }
static monix::vk::VulkanResourceTracker& tracker() { return monix::vk::GlobalResourceTracker(); }
static monix::vk::VulkanDescriptorManager& descMgr() { return monix::vk::GlobalDescriptorManager(); }

bool vk_desc::createDescriptorPool(VkCtx& ctx) {
    auto& r = ctx.r;
    VkDescriptorPoolSize poolSizes[] = {
        { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, kMaxDescriptorSets },
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, kMaxUniformBuffers },
    };

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    poolInfo.maxSets = kMaxDescriptorSets;
    poolInfo.poolSizeCount = 2;
    poolInfo.pPoolSizes = poolSizes;

    // R301-R307: validate pool sizes
    for (uint32_t i = 0; i < poolInfo.poolSizeCount; i++) {
        if (poolSizes[i].descriptorCount == 0) {
            OutputDebugStringA("[VK] createDescriptorPool: pool size descriptorCount is 0\n");
            return false;
        }
    }

    VkResult result = pfn_vkCreateDescriptorPool(r.device_, &poolInfo, nullptr, &r.descPool_);
    if (result != VK_SUCCESS) {
        vkLog().onError(result, "createDescriptorPool", "VkDescriptorPool");
    } else if (r.descPool_) {
        tracker().track(monix::vk::VulkanResourceType::DescriptorPool,
            reinterpret_cast<uint64_t>(r.descPool_), "VkDescriptorPool");
        // R301-R310: register pool with descriptor manager
        descMgr().createPool(r.device_, kMaxDescriptorSets);
    }
    return result == VK_SUCCESS;
}

VkDescriptorSetLayout vk_desc::createDescriptorSetLayout(VkCtx& ctx,
    std::span<const VkDescriptorSetLayoutBinding> bindings) {
    auto& r = ctx.r;

    // R311-R320: validate binding descriptors
    if (bindings.empty()) {
        OutputDebugStringA("[VK] createDescriptorSetLayout: no bindings provided\n");
        return VK_NULL_HANDLE;
    }
    for (size_t i = 0; i < bindings.size(); i++) {
        if (bindings[i].descriptorCount == 0) {
            char buf[128];
            sprintf_s(buf, "[VK] createDescriptorSetLayout: binding[%zu] descriptorCount=0\n", i);
            OutputDebugStringA(buf);
            return VK_NULL_HANDLE;
        }
        if (bindings[i].stageFlags == 0) {
            char buf[128];
            sprintf_s(buf, "[VK] createDescriptorSetLayout: binding[%zu] stageFlags=0\n", i);
            OutputDebugStringA(buf);
            return VK_NULL_HANDLE;
        }
    }

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = static_cast<uint32_t>(bindings.size());
    layoutInfo.pBindings = bindings.data();

    VkDescriptorSetLayout layout = VK_NULL_HANDLE;
    VkResult result = pfn_vkCreateDescriptorSetLayout(r.device_, &layoutInfo, nullptr, &layout);
    if (result != VK_SUCCESS) {
        vkLog().onError(result, "createDescriptorSetLayout", "VkDescriptorSetLayout");
    } else if (layout) {
        tracker().track(monix::vk::VulkanResourceType::DescriptorSetLayout,
            reinterpret_cast<uint64_t>(layout), "VkDescriptorSetLayout");
    }
    return layout;
}

void vk_desc::destroyDescriptorSetLayout(VkCtx& ctx, VkDescriptorSetLayout layout) {
    auto& r = ctx.r;
    if (layout) {
        tracker().untrack(reinterpret_cast<uint64_t>(layout));
        pfn_vkDestroyDescriptorSetLayout(r.device_, layout, nullptr);
    }
}

VkDescriptorSet vk_desc::allocateDescriptorSet(VkCtx& ctx, VkDescriptorSetLayout layout) {
    auto& r = ctx.r;
    if (layout == VK_NULL_HANDLE) {
        OutputDebugStringA("[VK] allocateDescriptorSet: layout is VK_NULL_HANDLE\n");
        return VK_NULL_HANDLE;
    }
    if (r.descPool_ == VK_NULL_HANDLE) {
        OutputDebugStringA("[VK] allocateDescriptorSet: descPool_ is VK_NULL_HANDLE\n");
        return VK_NULL_HANDLE;
    }
    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = r.descPool_;
    allocInfo.descriptorSetCount = 1;
    allocInfo.pSetLayouts = &layout;

    VkDescriptorSet set = VK_NULL_HANDLE;
    VkResult result = pfn_vkAllocateDescriptorSets(r.device_, &allocInfo, &set);
    if (result == VK_ERROR_FRAGMENTED_POOL) {
        auto newPool = descMgr().createPool(r.device_, 64);
        if (newPool) {
            tracker().untrack(reinterpret_cast<uint64_t>(r.descPool_));
            pfn_vkDestroyDescriptorPool(r.device_, r.descPool_, nullptr);
            r.descPool_ = newPool;
            allocInfo.descriptorPool = newPool;
            tracker().track(monix::vk::VulkanResourceType::DescriptorPool,
                reinterpret_cast<uint64_t>(r.descPool_), "VkDescriptorPool");
            result = pfn_vkAllocateDescriptorSets(r.device_, &allocInfo, &set);
        }
    }
    if (result != VK_SUCCESS) {
        vkLog().onError(result, "allocateDescriptorSet", "VkDescriptorSet");
    } else if (set) {
        tracker().track(monix::vk::VulkanResourceType::DescriptorSet,
            reinterpret_cast<uint64_t>(set), "VkDescriptorSet");
    }
    return set;
}

void vk_desc::updateDescriptorSetTexture(VkCtx& ctx, VkDescriptorSet set, uint32_t binding,
                                           VkImageView view, VkSampler sampler, VkImageLayout layout) {
    auto& r = ctx.r;
    if (set == VK_NULL_HANDLE) return;
    if (view == VK_NULL_HANDLE) return;
    if (sampler == VK_NULL_HANDLE) return;

    VkDescriptorImageInfo imageInfo{};
    imageInfo.imageLayout = layout;
    imageInfo.imageView = view;
    imageInfo.sampler = sampler;

    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = set;
    write.dstBinding = binding;
    write.dstArrayElement = 0;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.descriptorCount = 1;
    write.pImageInfo = &imageInfo;

    pfn_vkUpdateDescriptorSets(r.device_, 1, &write, 0, nullptr);
}

void vk_desc::updateDescriptorSetUniform(VkCtx& ctx, VkDescriptorSet set, uint32_t binding,
                                           VkBuffer buffer, VkDeviceSize range) {
    auto& r = ctx.r;
    if (set == VK_NULL_HANDLE) return;
    if (buffer == VK_NULL_HANDLE) return;
    if (range == 0 || range == VK_WHOLE_SIZE) return;

    VkDescriptorBufferInfo bufferInfo{};
    bufferInfo.buffer = buffer;
    bufferInfo.offset = 0;
    bufferInfo.range = range;

    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = set;
    write.dstBinding = binding;
    write.dstArrayElement = 0;
    write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    write.descriptorCount = 1;
    write.pBufferInfo = &bufferInfo;

    pfn_vkUpdateDescriptorSets(r.device_, 1, &write, 0, nullptr);
}
