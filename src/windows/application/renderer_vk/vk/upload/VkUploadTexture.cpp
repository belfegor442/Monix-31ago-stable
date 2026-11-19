#include "vk/upload/VkUploadTexture.hpp"
#include "vulkan_renderer.h"
#include "vk/vk_globals.hpp"
#include "vk/buffer/VkBuffer.hpp"
#include "vk/image/VkImage.hpp"
#include "vk/cmd/VkCmdRecording.hpp"
#include "renderer_vk/core/VulkanUploadManager.hpp"

struct VkCtx { VulkanRenderer& r; };

static monix::vk::VulkanUploadManager& uplMgr() { return monix::vk::GlobalUploadManager(); }

bool vk_upl::uploadTexture(VkCtx& ctx, const void* bgraPixels, uint32_t w, uint32_t h) {
    return uploadTextureToImage(ctx, bgraPixels, w, h, true);
}

bool vk_upl::uploadTextureToImage(VkCtx& ctx, const void* bgraPixels, uint32_t w, uint32_t h, bool blitToSwapchain) {
    auto& r = ctx.r;
    if (!r.frameActive_ || !bgraPixels || w == 0 || h == 0) return false;
    if (w > 16384 || h > 16384) return false;

    VkDeviceSize dataSize = static_cast<VkDeviceSize>(w) * h * 4;
    if (dataSize > 0x100000000ULL) return false;
    if (dataSize == 0) return false;

    // Ensure staging/image exist BEFORE beginUpload so slots are meaningful,
    // and release the upload-manager slot on every exit path.
    if (!r.uploadCreated_ || r.uploadStaging_.size < dataSize) {
        vk_buf::destroyBuffer(ctx, r.uploadStaging_);
        vk_img::destroyImage(ctx, r.uploadImage_);
        r.uploadCreated_ = false;
        r.uploadStaging_ = vk_buf::createBuffer(ctx, dataSize,
            VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        if (!r.uploadStaging_.buffer || !r.uploadStaging_.mapped) {
            vk_buf::destroyBuffer(ctx, r.uploadStaging_);
            return false;
        }
        r.uploadImage_ = vk_img::createImage(ctx, w, h, VK_FORMAT_B8G8R8A8_SRGB, false, false);
        if (!r.uploadImage_.image) {
            vk_buf::destroyBuffer(ctx, r.uploadStaging_);
            vk_img::destroyImage(ctx, r.uploadImage_);
            return false;
        }
        r.uploadCreated_ = true;
    } else if (r.uploadImage_.width != w || r.uploadImage_.height != h) {
        vk_img::destroyImage(ctx, r.uploadImage_);
        r.uploadImage_ = vk_img::createImage(ctx, w, h, VK_FORMAT_B8G8R8A8_SRGB, false, false);
        if (!r.uploadImage_.image) {
            vk_buf::destroyBuffer(ctx, r.uploadStaging_);
            r.uploadCreated_ = false;
            return false;
        }
    }

    uint32_t uploadId = uplMgr().beginUpload(
        r.uploadStaging_.buffer, r.uploadImage_.image, w, h, dataSize, blitToSwapchain, r.currentFrame_);
    if (uploadId == 0) return false;

    auto releaseSlot = [uploadId](bool ok) {
        if (ok) uplMgr().completeUpload(uploadId);
        else uplMgr().failUpload(uploadId);
    };

    if (!r.uploadStaging_.mapped) {
        releaseSlot(false);
        return false;
    }
    vk_buf::uploadBuffer(ctx, r.uploadStaging_, bgraPixels, dataSize);

    vk_rec::cmdTransitionLayout(ctx, r.uploadImage_, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vk_rec::cmdCopyBufferToImage(ctx, r.uploadStaging_, r.uploadImage_, w, h);

    if (blitToSwapchain) {
        vk_rec::cmdTransitionLayout(ctx, r.uploadImage_, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);

        vk_rec::cmdTransitionImage(ctx, r.currentSwapchainImage(),
            VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

        VkImageBlit region{};
        region.srcOffsets[0] = { 0, static_cast<int32_t>(h), 0 };
        region.srcOffsets[1] = { static_cast<int32_t>(w), 0, 1 };
        region.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        region.srcSubresource.layerCount = 1;
        region.dstOffsets[0] = { 0, 0, 0 };
        region.dstOffsets[1] = { static_cast<int32_t>(r.swapchainExtent_.width),
                                  static_cast<int32_t>(r.swapchainExtent_.height), 1 };
        region.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        region.dstSubresource.layerCount = 1;

        pfn_vkCmdBlitImage(r.cmdBuffers_[r.currentFrame_],
            r.uploadImage_.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            r.currentSwapchainImage(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            1, &region, VK_FILTER_LINEAR);

        vk_rec::cmdTransitionImage(ctx, r.currentSwapchainImage(),
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    } else {
        vk_rec::cmdTransitionLayout(ctx, r.uploadImage_, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }

    releaseSlot(true);
    return true;
}
