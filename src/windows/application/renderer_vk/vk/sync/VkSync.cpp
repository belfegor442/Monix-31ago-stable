#include "vk/sync/VkSync.hpp"
#include "vulkan_renderer.h"
#include "vk/vk_globals.hpp"
#include "renderer_vk/core/VkResultClassifier.hpp"
#include "renderer_vk/core/VulkanErrorLog.hpp"
#include "renderer_vk/core/VulkanSyncTracker.hpp"
#include "renderer_vk/core/VulkanGpuScheduler.hpp"

struct VkCtx { VulkanRenderer& r; };

static monix::vk::VulkanErrorLog& vkLog() { return monix::vk::GlobalVulkanErrorLog(); }
static monix::vk::VulkanSyncTracker& syncTracker() { return monix::vk::GlobalSyncTracker(); }
static monix::vk::VulkanGpuScheduler& gpuScheduler() { return monix::vk::GlobalGpuScheduler(); }

bool vk_sync::createSyncObjects(VkCtx& ctx) {
    auto& r = ctx.r;
    VkSemaphoreCreateInfo semInfo{};
    semInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    for (uint32_t i = 0; i < kMaxFramesInFlight; i++) {
        VkResult sem1 = pfn_vkCreateSemaphore(r.device_, &semInfo, nullptr, &r.imageAvailableSem_[i]);
        VkResult sem2 = pfn_vkCreateSemaphore(r.device_, &semInfo, nullptr, &r.renderFinishedSem_[i]);
        VkResult fen  = pfn_vkCreateFence(r.device_, &fenceInfo, nullptr, &r.inFlightFences_[i]);
        if (sem1 != VK_SUCCESS || sem2 != VK_SUCCESS || fen != VK_SUCCESS) {
            char ctx_name[64]; sprintf_s(ctx_name, "sync.frame[%u]", i);
            vkLog().onError(sem1 != VK_SUCCESS ? sem1 : (sem2 != VK_SUCCESS ? sem2 : fen), "createSyncObjects", ctx_name);
            for (uint32_t j = 0; j <= i; j++) {
                if (r.imageAvailableSem_[j]) { pfn_vkDestroySemaphore(r.device_, r.imageAvailableSem_[j], nullptr); r.imageAvailableSem_[j] = VK_NULL_HANDLE; }
                if (r.renderFinishedSem_[j]) { pfn_vkDestroySemaphore(r.device_, r.renderFinishedSem_[j], nullptr); r.renderFinishedSem_[j] = VK_NULL_HANDLE; }
                if (r.inFlightFences_[j]) { pfn_vkDestroyFence(r.device_, r.inFlightFences_[j], nullptr); r.inFlightFences_[j] = VK_NULL_HANDLE; }
            }
            return false;
        }
        // Track sync objects (R118-R123)
        syncTracker().trackSemaphore(reinterpret_cast<uint64_t>(r.imageAvailableSem_[i]), i, "imageAvailable");
        syncTracker().trackSemaphore(reinterpret_cast<uint64_t>(r.renderFinishedSem_[i]), i, "renderFinished");
        syncTracker().trackFence(reinterpret_cast<uint64_t>(r.inFlightFences_[i]), i, "inFlightFence");
    }

    // R271-R280: initialize GPU scheduler with device/queue info
    gpuScheduler().init(r.device_, r.physDev_, r.graphicsFamily_);

    return true;
}
