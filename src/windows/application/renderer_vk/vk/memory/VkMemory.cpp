#include "vk/memory/VkMemory.hpp"
#include "vulkan_renderer.h"
#include "vk/vk_globals.hpp"
#include "renderer_vk/core/VkResultClassifier.hpp"
#include "renderer_vk/core/VulkanErrorLog.hpp"
#include "renderer_vk/core/VkMemoryStats.hpp"
#include "renderer_vk/core/VulkanMemoryAllocator.hpp"
#include "renderer_vk/core/VulkanOwnershipGraph.hpp"

struct VkCtx { VulkanRenderer& r; };

static monix::vk::VulkanErrorLog& vkLog() { return monix::vk::GlobalVulkanErrorLog(); }
static monix::vk::VkMemoryStats& memStats() { return monix::vk::GlobalMemoryStats(); }
static monix::vk::VulkanOwnershipGraph& ownershipGraph() { return monix::vk::GlobalOwnershipGraph(); }

uint32_t vk_mem::findMemoryType(VkCtx& ctx, uint32_t typeFilter, VkMemoryPropertyFlags props) {
    auto& r = ctx.r;
    VkPhysicalDeviceMemoryProperties memProps{};
    pfn_vkGetPhysicalDeviceMemoryProperties(r.physDev_, &memProps);

    for (uint32_t i = 0; i < memProps.memoryTypeCount; i++) {
        if ((typeFilter & (1u << i)) && (memProps.memoryTypes[i].propertyFlags & props) == props) {
            return i;
        }
    }
    vkLog().onError(VK_ERROR_FEATURE_NOT_PRESENT, "findMemoryType", "no matching type");
    return UINT32_MAX;
}

bool vk_mem::allocateImageMemory(VkCtx& ctx, VkImage image, VkMemoryPropertyFlags props, VkDeviceMemory* outMem) {
    auto& r = ctx.r;
    if (!outMem) return false;
    if (image == VK_NULL_HANDLE) return false;
    if (r.device_ == VK_NULL_HANDLE) return false;

    VkMemoryRequirements memReqs{};
    pfn_vkGetImageMemoryRequirements(r.device_, image, &memReqs);

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memReqs.size;
    allocInfo.memoryTypeIndex = findMemoryType(ctx, memReqs.memoryTypeBits, props);

    if (allocInfo.memoryTypeIndex == UINT32_MAX) return false;

    VkResult result = pfn_vkAllocateMemory(r.device_, &allocInfo, nullptr, outMem);
    if (result != VK_SUCCESS) {
        vkLog().onError(result, "allocateImageMemory", "vkAllocateMemory");
        return false;
    }
    memStats().onAllocate(*outMem, allocInfo.allocationSize, allocInfo.memoryTypeIndex);

    // R164-R170: track ownership in graph
    ownershipGraph().addNode(reinterpret_cast<uint64_t>(*outMem),
        monix::vk::ResourceOwner::GpuGraphics, "VkDeviceMemory");
    ownershipGraph().addEdge(reinterpret_cast<uint64_t>(image),
        reinterpret_cast<uint64_t>(*outMem));

    result = pfn_vkBindImageMemory(r.device_, image, *outMem, 0);
    if (result != VK_SUCCESS) {
        vkLog().onError(result, "allocateImageMemory", "vkBindImageMemory");
        memStats().onFree(*outMem, allocInfo.allocationSize, allocInfo.memoryTypeIndex);
        ownershipGraph().removeNode(reinterpret_cast<uint64_t>(*outMem));
        pfn_vkFreeMemory(r.device_, *outMem, nullptr);
        *outMem = VK_NULL_HANDLE;
        return false;
    }
    return true;
}
