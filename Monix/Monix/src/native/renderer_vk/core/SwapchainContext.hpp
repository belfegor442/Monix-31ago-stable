#pragma once

#include <cstdint>
#include <vector>

#include "vulkan-headers/vulkan.h"

namespace monix::vk {

enum class SwapchainState : uint8_t {
    Uninitialized,
    SurfaceCreated,
    CapabilitiesQueried,
    FormatSelected,
    PresentModeSelected,
    Created,
    ImagesAcquired,
   ImageViewsCreated,
    Valid,
    NeedsRecreation,
    Recreating,
    Lost,
    Error
};

inline const char* SwapchainStateName(SwapchainState s) {
    switch (s) {
        case SwapchainState::Uninitialized:    return "Uninitialized";
        case SwapchainState::SurfaceCreated:   return "SurfaceCreated";
        case SwapchainState::CapabilitiesQueried: return "CapabilitiesQueried";
        case SwapchainState::FormatSelected:   return "FormatSelected";
        case SwapchainState::PresentModeSelected: return "PresentModeSelected";
        case SwapchainState::Created:          return "Created";
        case SwapchainState::ImagesAcquired:   return "ImagesAcquired";
        case SwapchainState::ImageViewsCreated: return "ImageViewsCreated";
        case SwapchainState::Valid:            return "Valid";
        case SwapchainState::NeedsRecreation:  return "NeedsRecreation";
        case SwapchainState::Recreating:       return "Recreating";
        case SwapchainState::Lost:             return "Lost";
        case SwapchainState::Error:            return "Error";
        default:                               return "Unknown";
    }
}

struct SwapchainCapabilities {
    VkSurfaceCapabilitiesKHR caps{};
    std::vector<VkSurfaceFormatKHR> formats;
    std::vector<VkPresentModeKHR> presentModes;
    bool queried = false;
};

struct SwapchainConfig {
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkColorSpaceKHR colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
    VkExtent2D extent{0, 0};
    uint32_t imageCount = 0;
    VkImageUsageFlags imageUsage = 0;
    VkCompositeAlphaFlagBitsKHR compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    VkSharingMode sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    uint32_t queueFamilyIndexCount = 0;
    const uint32_t* queueFamilyIndices = nullptr;
    VkSurfaceTransformFlagBitsKHR preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    bool oldSwapchainValid = false;
};

struct SwapchainContext {
    SwapchainState state = SwapchainState::Uninitialized;
    SwapchainCapabilities caps;
    SwapchainConfig config;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkSwapchainKHR oldSwapchain = VK_NULL_HANDLE;
    std::vector<VkImage> images;
    std::vector<VkImageView> imageViews;
    uint32_t imageCount = 0;
    uint32_t currentImageIndex = 0;
    bool suboptimal = false;
    bool needsRecreation = false;
    uint64_t lastRecreationNs = 0;

    bool canAcquire() const { return state == SwapchainState::Valid; }
    bool canPresent() const { return state == SwapchainState::Valid; }
    bool needsResize() const { return state == SwapchainState::NeedsRecreation || needsRecreation; }

    bool transition(SwapchainState next) {
        if (!validTransition(state, next)) return false;
        state = next;
        return true;
    }

    static bool validTransition(SwapchainState from, SwapchainState to) {
        switch (from) {
            case SwapchainState::Uninitialized:
                return to == SwapchainState::SurfaceCreated || to == SwapchainState::Error;
            case SwapchainState::SurfaceCreated:
                return to == SwapchainState::CapabilitiesQueried || to == SwapchainState::Error;
            case SwapchainState::CapabilitiesQueried:
                return to == SwapchainState::FormatSelected || to == SwapchainState::Error;
            case SwapchainState::FormatSelected:
                return to == SwapchainState::PresentModeSelected || to == SwapchainState::Error;
            case SwapchainState::PresentModeSelected:
                return to == SwapchainState::Created || to == SwapchainState::Error;
            case SwapchainState::Created:
                return to == SwapchainState::ImagesAcquired || to == SwapchainState::Error;
            case SwapchainState::ImagesAcquired:
                return to == SwapchainState::ImageViewsCreated || to == SwapchainState::Error;
            case SwapchainState::ImageViewsCreated:
                return to == SwapchainState::Valid || to == SwapchainState::Error;
            case SwapchainState::Valid:
                return to == SwapchainState::NeedsRecreation || to == SwapchainState::Lost || to == SwapchainState::Recreating;
            case SwapchainState::NeedsRecreation:
                return to == SwapchainState::Recreating || to == SwapchainState::Error;
            case SwapchainState::Recreating:
                return to == SwapchainState::Valid || to == SwapchainState::Error || to == SwapchainState::Lost;
            case SwapchainState::Lost:
                return to == SwapchainState::Recreating || to == SwapchainState::Error;
            case SwapchainState::Error:
                return to == SwapchainState::Recreating || to == SwapchainState::Uninitialized;
            default:
                return false;
        }
    }
};

}
