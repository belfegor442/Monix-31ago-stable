#include "vk/swapchain/VkSwapchain.hpp"
#include "vulkan_renderer.h"
#include "vk/vk_globals.hpp"
#include "renderer_vk/core/VkResultClassifier.hpp"
#include "renderer_vk/core/VulkanErrorLog.hpp"
#include "renderer_vk/core/VulkanImageLayoutTracker.hpp"
#include <algorithm>
#include <vector>

struct VkCtx { VulkanRenderer& r; };

static monix::vk::VulkanErrorLog& vkLog() { return monix::vk::GlobalVulkanErrorLog(); }
static monix::vk::VulkanImageLayoutTracker& layoutTracker() { return monix::vk::GlobalImageLayoutTracker(); }

bool vk_swap::createSurface(VkCtx& ctx, HWND hwnd) {
    auto& r = ctx.r;
    if (!hwnd || !IsWindow(hwnd)) {
        vkLog().onError(VK_ERROR_INITIALIZATION_FAILED, "createSurface", "invalid HWND");
        return false;
    }
    VkWin32SurfaceCreateInfoKHR createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
    createInfo.hinstance = GetModuleHandleA(nullptr);
    createInfo.hwnd = hwnd;

    VkResult result = pfn_vkCreateWin32SurfaceKHR(r.instance_, &createInfo, nullptr, &r.surface_);
    if (result != VK_SUCCESS) {
        vkLog().onError(result, "createSurface", "VkSurfaceKHR");
        return false;
    }
    return true;
}

bool vk_swap::createSwapchain(VkCtx& ctx, uint32_t width, uint32_t height) {
    auto& r = ctx.r;

    VkSurfaceCapabilitiesKHR caps{};
    VkResult capsResult = pfn_vkGetPhysicalDeviceSurfaceCapabilitiesKHR(r.physDev_, r.surface_, &caps);
    if (capsResult != VK_SUCCESS) {
        vkLog().onError(capsResult, "createSwapchain", "getSurfaceCapabilities");
        return false;
    }

    uint32_t formatCount = 0;
    VkResult fmtResult1 = pfn_vkGetPhysicalDeviceSurfaceFormatsKHR(r.physDev_, r.surface_, &formatCount, nullptr);
    if (fmtResult1 != VK_SUCCESS || formatCount == 0) {
        vkLog().onError(fmtResult1 != VK_SUCCESS ? fmtResult1 : VK_ERROR_UNKNOWN,
            "createSwapchain", "getSurfaceFormats(count)");
        return false;
    }
    std::vector<VkSurfaceFormatKHR> formats(formatCount);
    VkResult fmtResult2 = pfn_vkGetPhysicalDeviceSurfaceFormatsKHR(r.physDev_, r.surface_, &formatCount, formats.data());
    if (fmtResult2 != VK_SUCCESS || formatCount == 0) {
        vkLog().onError(fmtResult2 != VK_SUCCESS ? fmtResult2 : VK_ERROR_UNKNOWN,
            "createSwapchain", "getSurfaceFormats(data)");
        return false;
    }

    uint32_t presentModeCount = 0;
    VkResult pmResult = pfn_vkGetPhysicalDeviceSurfacePresentModesKHR(r.physDev_, r.surface_, &presentModeCount, nullptr);
    if (pmResult != VK_SUCCESS) {
        vkLog().onError(pmResult, "createSwapchain", "getPresentModes(count)");
        return false;
    }
    std::vector<VkPresentModeKHR> presentModes(presentModeCount);
    if (presentModeCount > 0) {
        pmResult = pfn_vkGetPhysicalDeviceSurfacePresentModesKHR(r.physDev_, r.surface_, &presentModeCount, presentModes.data());
        if (pmResult != VK_SUCCESS) {
            vkLog().onError(pmResult, "createSwapchain", "getPresentModes(data)");
            return false;
        }
    }

    VkSurfaceFormatKHR chosenFormat = formats[0];
    // R049-R050: prefer SRGB, then UNORM, then any
    bool foundFormat = false;
    for (auto& f : formats) {
        if (f.format == VK_FORMAT_B8G8R8A8_SRGB && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            chosenFormat = f;
            foundFormat = true;
            break;
        }
    }
    if (!foundFormat) {
        for (auto& f : formats) {
            if (f.format == VK_FORMAT_B8G8R8A8_UNORM && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                chosenFormat = f;
                foundFormat = true;
                break;
            }
        }
    }
    if (!foundFormat) {
        for (auto& f : formats) {
            if (f.format == VK_FORMAT_B8G8R8A8_UNORM) {
                chosenFormat = f;
                foundFormat = true;
                break;
            }
        }
    }
    if (!foundFormat) {
        // R055-R060: fallback to first available format
        chosenFormat = formats[0];
    }

    VkPresentModeKHR chosenPresentMode = VK_PRESENT_MODE_FIFO_KHR;
    // R055-R060: validate present modes and prefer mailbox
    bool foundMailbox = false;
    for (auto m : presentModes) {
        if (m == VK_PRESENT_MODE_MAILBOX_KHR) {
            chosenPresentMode = VK_PRESENT_MODE_MAILBOX_KHR;
            foundMailbox = true;
            break;
        }
    }
    // R061-R066: validate image count within capabilities
    uint32_t imageCount = caps.minImageCount + 1;
    if (imageCount < caps.minImageCount) {
        imageCount = caps.minImageCount;
    }
    if (caps.maxImageCount > 0 && imageCount > caps.maxImageCount) {
        imageCount = caps.maxImageCount;
    }
    if (imageCount < 1) imageCount = 1;

    VkExtent2D extent = caps.currentExtent;
    if (extent.width == UINT32_MAX) {
        extent.width = width;
        extent.height = height;
    }
    extent.width = std::clamp(extent.width, caps.minImageExtent.width, caps.maxImageExtent.width);
    extent.height = std::clamp(extent.height, caps.minImageExtent.height, caps.maxImageExtent.height);

    r.oldSwapchain_ = r.swapchain_;

    VkSwapchainCreateInfoKHR createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    createInfo.surface = r.surface_;
    createInfo.minImageCount = imageCount;
    createInfo.imageFormat = chosenFormat.format;
    createInfo.imageColorSpace = chosenFormat.colorSpace;
    createInfo.imageExtent = extent;
    createInfo.imageArrayLayers = 1;
    createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    createInfo.preTransform = caps.currentTransform;
    createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    createInfo.presentMode = chosenPresentMode;
    createInfo.clipped = VK_TRUE;
    createInfo.oldSwapchain = r.oldSwapchain_;

    uint32_t queueFamilyIndices[] = { r.graphicsFamily_, r.presentFamily_ };
    if (r.graphicsFamily_ != r.presentFamily_) {
        createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        createInfo.queueFamilyIndexCount = 2;
        createInfo.pQueueFamilyIndices = queueFamilyIndices;
    } else {
        createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    }

    VkResult result = pfn_vkCreateSwapchainKHR(r.device_, &createInfo, nullptr, &r.swapchain_);
    if (result != VK_SUCCESS) {
        vkLog().onError(result, "createSwapchain", "vkCreateSwapchainKHR");
        if (r.oldSwapchain_) {
            pfn_vkDestroySwapchainKHR(r.device_, r.oldSwapchain_, nullptr);
            r.oldSwapchain_ = VK_NULL_HANDLE;
        }
        return false;
    }

    if (r.oldSwapchain_) {
        pfn_vkDestroySwapchainKHR(r.device_, r.oldSwapchain_, nullptr);
        r.oldSwapchain_ = VK_NULL_HANDLE;
    }

    uint32_t swapImageCount = 0;
    VkResult qResult1 = pfn_vkGetSwapchainImagesKHR(r.device_, r.swapchain_, &swapImageCount, nullptr);
    if (qResult1 != VK_SUCCESS || swapImageCount == 0) {
        vkLog().onError(qResult1 != VK_SUCCESS ? qResult1 : VK_ERROR_UNKNOWN, "createSwapchain", "getSwapchainImages(count)");
        pfn_vkDestroySwapchainKHR(r.device_, r.swapchain_, nullptr);
        r.swapchain_ = VK_NULL_HANDLE;
        return false;
    }
    r.swapchainImages_.resize(swapImageCount);
    VkResult qResult2 = pfn_vkGetSwapchainImagesKHR(r.device_, r.swapchain_, &swapImageCount, r.swapchainImages_.data());
    if (qResult2 != VK_SUCCESS) {
        vkLog().onError(qResult2, "createSwapchain", "getSwapchainImages(data)");
        r.swapchainImages_.clear();
        pfn_vkDestroySwapchainKHR(r.device_, r.swapchain_, nullptr);
        r.swapchain_ = VK_NULL_HANDLE;
        return false;
    }

    r.swapchainImageViews_.resize(swapImageCount);
    for (uint32_t i = 0; i < swapImageCount; i++) {
        VkImageViewCreateInfo viewInfo{};
        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewInfo.image = r.swapchainImages_[i];
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = chosenFormat.format;
        viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        viewInfo.subresourceRange.baseMipLevel = 0;
        viewInfo.subresourceRange.levelCount = 1;
        viewInfo.subresourceRange.baseArrayLayer = 0;
        viewInfo.subresourceRange.layerCount = 1;

        result = pfn_vkCreateImageView(r.device_, &viewInfo, nullptr, &r.swapchainImageViews_[i]);
        if (result != VK_SUCCESS) {
            char buf[64]; sprintf_s(buf, "swapchain.imageView[%u]", i);
            vkLog().onError(result, "createSwapchain", buf);
            for (uint32_t created = 0; created < i; ++created) {
                if (r.swapchainImageViews_[created]) {
                    pfn_vkDestroyImageView(r.device_, r.swapchainImageViews_[created], nullptr);
                }
            }
            r.swapchainImageViews_.clear();
            r.swapchainImages_.clear();
            pfn_vkDestroySwapchainKHR(r.device_, r.swapchain_, nullptr);
            r.swapchain_ = VK_NULL_HANDLE;
            return false;
        }
    }

    r.swapchainFormat_ = chosenFormat.format;
    r.swapchainExtent_ = extent;

    // R093-R095: track initial layout of swapchain images
    for (uint32_t i = 0; i < swapImageCount; i++) {
        layoutTracker().updateLayout(r.swapchainImages_[i], 0, 0,
            VK_IMAGE_LAYOUT_UNDEFINED, 0);
    }

    return true;
}

void vk_swap::destroySwapchain(VkCtx& ctx) {
    auto& r = ctx.r;
    // R093-R095: cleanup tracked layouts for swapchain images
    for (auto img : r.swapchainImages_) {
        layoutTracker().removeImage(img);
    }
    for (auto view : r.swapchainImageViews_) {
        if (view) pfn_vkDestroyImageView(r.device_, view, nullptr);
    }
    r.swapchainImageViews_.clear();
    r.swapchainImages_.clear();

    if (r.swapchain_) {
        pfn_vkDestroySwapchainKHR(r.device_, r.swapchain_, nullptr);
        r.swapchain_ = VK_NULL_HANDLE;
    }
}

void vk_swap::resize(VkCtx& ctx, uint32_t width, uint32_t height) {
    auto& r = ctx.r;
    if (!r.initialized_ || width == 0 || height == 0) return;

    // R083: device wait idle before teardown
    pfn_vkDeviceWaitIdle(r.device_);

    // R075/R080: save old swapchain, destroy current, attempt recreation
    // R081/R082: check createSwapchain result and restore on failure
    VkSwapchainKHR oldSwapchain = r.swapchain_;
    r.swapchain_ = VK_NULL_HANDLE;

    // Clear images/views before destroying the swapchain
    for (auto img : r.swapchainImages_) {
        layoutTracker().removeImage(img);
    }
    for (auto view : r.swapchainImageViews_) {
        if (view) pfn_vkDestroyImageView(r.device_, view, nullptr);
    }
    r.swapchainImageViews_.clear();
    r.swapchainImages_.clear();

    if (!createSwapchain(ctx, width, height)) {
        // R082: recreation failed — old swapchain may still be valid, log error
        vkLog().onError(VK_ERROR_OUT_OF_DATE_KHR, "resize", "createSwapchain failed during resize");
        if (oldSwapchain) {
            pfn_vkDestroySwapchainKHR(r.device_, oldSwapchain, nullptr);
        }
    } else if (oldSwapchain) {
        // R075: old swapchain properly replaced by new one, destroy it
        pfn_vkDestroySwapchainKHR(r.device_, oldSwapchain, nullptr);
    }
}
