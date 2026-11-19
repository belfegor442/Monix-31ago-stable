#include "vk/image/VkImage.hpp"
#include "vulkan_renderer.h"
#include "vk/vk_globals.hpp"
#include "vk/memory/VkMemory.hpp"
#include "renderer_vk/core/VkResultClassifier.hpp"
#include "renderer_vk/core/VulkanErrorLog.hpp"
#include "renderer_vk/core/VulkanResourceTracker.hpp"
#include "renderer_vk/core/VulkanImageLayoutTracker.hpp"
#include "renderer_vk/core/VulkanOwnershipGraph.hpp"

struct VkCtx { VulkanRenderer& r; };

static monix::vk::VulkanErrorLog& vkLog() { return monix::vk::GlobalVulkanErrorLog(); }
static monix::vk::VulkanResourceTracker& tracker() { return monix::vk::GlobalResourceTracker(); }
static monix::vk::VulkanImageLayoutTracker& layoutTracker() { return monix::vk::GlobalImageLayoutTracker(); }
static monix::vk::VulkanOwnershipGraph& ownershipGraph() { return monix::vk::GlobalOwnershipGraph(); }

VkImageResource vk_img::createImage(VkCtx& ctx, uint32_t w, uint32_t h, VkFormat fmt,
                                     bool renderTarget, bool cpuReadable) {
    auto& r = ctx.r;
    VkImageResource result{};

    // R531-R540: validate image dimensions
    if (w == 0 || h == 0) return result;
    if (w > 16384 || h > 16384) {
        vkLog().onError(VK_ERROR_TOO_MANY_OBJECTS, "createImage", "dimensions exceed 16384");
        return result;
    }
    // Validate format is not UNDEFINED
    if (fmt == VK_FORMAT_UNDEFINED) {
        vkLog().onError(VK_ERROR_FORMAT_NOT_SUPPORTED, "createImage", "format is UNDEFINED");
        return result;
    }

    VkImageCreateInfo imageInfo{};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.extent = { w, h, 1 };
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.format = fmt;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;

    if (renderTarget) {
        imageInfo.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    } else if (cpuReadable) {
        imageInfo.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    } else {
        imageInfo.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    }

    VkResult vr = pfn_vkCreateImage(r.device_, &imageInfo, nullptr, &result.image);
    if (vr != VK_SUCCESS) {
        vkLog().onError(vr, "createImage", "vkCreateImage");
        return result;
    }
    if (result.image) tracker().track(monix::vk::VulkanResourceType::Image,
        reinterpret_cast<uint64_t>(result.image), "VkImage");
    // R531-R540: track image ownership in graph
    if (result.image) ownershipGraph().addNode(reinterpret_cast<uint64_t>(result.image),
        monix::vk::ResourceOwner::GpuGraphics, "VkImage");

    VkMemoryPropertyFlags memProps = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    if (cpuReadable) {
        memProps = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
    }
    if (!vk_mem::allocateImageMemory(ctx, result.image, memProps, &result.memory)) {
        tracker().untrack(reinterpret_cast<uint64_t>(result.image));
        ownershipGraph().removeNode(reinterpret_cast<uint64_t>(result.image));
        pfn_vkDestroyImage(r.device_, result.image, nullptr);
        result.image = VK_NULL_HANDLE;
        return result;
    }
    if (result.memory) tracker().track(monix::vk::VulkanResourceType::DeviceMemory,
        reinterpret_cast<uint64_t>(result.memory), "VkImage.mem");

    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = result.image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = fmt;
    viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    viewInfo.subresourceRange.baseMipLevel = 0;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount = 1;

    vr = pfn_vkCreateImageView(r.device_, &viewInfo, nullptr, &result.view);
    if (vr != VK_SUCCESS) {
        vkLog().onError(vr, "createImage", "vkCreateImageView");
        tracker().untrack(reinterpret_cast<uint64_t>(result.image));
        pfn_vkDestroyImage(r.device_, result.image, nullptr);
        ownershipGraph().removeNode(reinterpret_cast<uint64_t>(result.image));
        tracker().untrack(reinterpret_cast<uint64_t>(result.memory));
        pfn_vkFreeMemory(r.device_, result.memory, nullptr);
        result.image = VK_NULL_HANDLE;
        result.memory = VK_NULL_HANDLE;
        return result;
    }
    if (result.view) tracker().track(monix::vk::VulkanResourceType::ImageView,
        reinterpret_cast<uint64_t>(result.view), "VkImage.view");

    result.format = fmt;
    result.width = w;
    result.height = h;
    result.isRenderTarget = renderTarget;
    result.currentLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    // Track initial layout (R216-R218)
    layoutTracker().updateLayout(result.image, 0, 0, VK_IMAGE_LAYOUT_UNDEFINED, 0);
    return result;
}

void vk_img::destroyImage(VkCtx& ctx, VkImageResource& img) {
    auto& r = ctx.r;
    if (img.view) {
        tracker().untrack(reinterpret_cast<uint64_t>(img.view));
        pfn_vkDestroyImageView(r.device_, img.view, nullptr);
    }
    if (img.image) {
        layoutTracker().removeImage(img.image);
        ownershipGraph().removeNode(reinterpret_cast<uint64_t>(img.image));
        tracker().untrack(reinterpret_cast<uint64_t>(img.image));
        pfn_vkDestroyImage(r.device_, img.image, nullptr);
    }
    if (img.memory) {
        tracker().untrack(reinterpret_cast<uint64_t>(img.memory));
        pfn_vkFreeMemory(r.device_, img.memory, nullptr);
    }
    img = {};
}
