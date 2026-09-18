#include "vk/sampler/VkSampler.hpp"
#include "vulkan_renderer.h"
#include "vk/vk_globals.hpp"
#include "renderer_vk/core/VkResultClassifier.hpp"
#include "renderer_vk/core/VulkanErrorLog.hpp"
#include "renderer_vk/core/VulkanResourceTracker.hpp"

struct VkCtx { VulkanRenderer& r; };

static monix::vk::VulkanErrorLog& vkLog() { return monix::vk::GlobalVulkanErrorLog(); }
static monix::vk::VulkanResourceTracker& tracker() { return monix::vk::GlobalResourceTracker(); }

VkSamplerResource vk_smp::createSampler(VkCtx& ctx, VkFilter minFilter, VkFilter magFilter,
                                          VkSamplerAddressMode wrapS, VkSamplerAddressMode wrapT,
                                          float borderColorR, float borderColorG,
                                          float borderColorB, float borderColorA) {
    auto& r = ctx.r;
    VkSamplerResource result{};

    // R124-R130: validate sampler parameters
    if (minFilter != VK_FILTER_NEAREST && minFilter != VK_FILTER_LINEAR) {
        vkLog().onError(VK_ERROR_FORMAT_NOT_SUPPORTED, "createSampler", "invalid minFilter");
        return result;
    }
    if (magFilter != VK_FILTER_NEAREST && magFilter != VK_FILTER_LINEAR) {
        vkLog().onError(VK_ERROR_FORMAT_NOT_SUPPORTED, "createSampler", "invalid magFilter");
        return result;
    }

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = magFilter;
    samplerInfo.minFilter = minFilter;
    samplerInfo.addressModeU = wrapS;
    samplerInfo.addressModeV = wrapT;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.anisotropyEnable = VK_FALSE;
    samplerInfo.maxAnisotropy = 1.0f;
    samplerInfo.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;
    samplerInfo.compareEnable = VK_FALSE;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    samplerInfo.minLod = 0.0f;
    samplerInfo.maxLod = VK_LOD_CLAMP_NONE;

    if (wrapS == VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER ||
        wrapT == VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER) {
        samplerInfo.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK;
    }

    VkResult vr = pfn_vkCreateSampler(r.device_, &samplerInfo, nullptr, &result.sampler);
    if (vr != VK_SUCCESS) {
        vkLog().onError(vr, "createSampler", "VkSampler");
    } else if (result.sampler) {
        tracker().track(monix::vk::VulkanResourceType::Sampler,
            reinterpret_cast<uint64_t>(result.sampler), "VkSampler");
    }
    return result;
}

void vk_smp::destroySampler(VkCtx& ctx, VkSamplerResource& s) {
    auto& r = ctx.r;
    if (s.sampler) {
        tracker().untrack(reinterpret_cast<uint64_t>(s.sampler));
        pfn_vkDestroySampler(r.device_, s.sampler, nullptr);
    }
    s = {};
}
