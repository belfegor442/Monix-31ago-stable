#include "vk/buffer/VkBuffer.hpp"
#include "vulkan_renderer.h"
#include "vk/vk_globals.hpp"
#include "vk/memory/VkMemory.hpp"
#include "renderer_vk/core/VkResultClassifier.hpp"
#include "renderer_vk/core/VulkanErrorLog.hpp"
#include "renderer_vk/core/VulkanResourceTracker.hpp"
#include "renderer_vk/core/VkMemoryStats.hpp"
#include <cstring>

struct VkCtx { VulkanRenderer& r; };

static monix::vk::VulkanErrorLog& vkLog() { return monix::vk::GlobalVulkanErrorLog(); }
static monix::vk::VulkanResourceTracker& tracker() { return monix::vk::GlobalResourceTracker(); }
static monix::vk::VkMemoryStats& memStats() { return monix::vk::GlobalMemoryStats(); }

VkBufferResource vk_buf::createBuffer(VkCtx& ctx, VkDeviceSize size, VkBufferUsageFlags usage,
                                       VkMemoryPropertyFlags props) {
    auto& r = ctx.r;
    VkBufferResource result{};
    if (size == 0) return result;
    // R181: overflow protection — cap at 256 MB per buffer
    constexpr VkDeviceSize kMaxBufferSize = 256ULL * 1024 * 1024;
    if (size > kMaxBufferSize) {
        vkLog().onError(VK_ERROR_TOO_MANY_OBJECTS, "createBuffer", "size exceeds 256 MB limit");
        return result;
    }

    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = size;
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VkResult vr = pfn_vkCreateBuffer(r.device_, &bufferInfo, nullptr, &result.buffer);
    if (vr != VK_SUCCESS) {
        vkLog().onError(vr, "createBuffer", "vkCreateBuffer");
        return result;
    }
    if (result.buffer) tracker().track(monix::vk::VulkanResourceType::Buffer,
        reinterpret_cast<uint64_t>(result.buffer), "VkBuffer");

    VkMemoryRequirements memReqs{};
    pfn_vkGetBufferMemoryRequirements(r.device_, result.buffer, &memReqs);

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memReqs.size;
    allocInfo.memoryTypeIndex = vk_mem::findMemoryType(ctx, memReqs.memoryTypeBits, props);

    if (allocInfo.memoryTypeIndex == UINT32_MAX) {
        tracker().untrack(reinterpret_cast<uint64_t>(result.buffer));
        pfn_vkDestroyBuffer(r.device_, result.buffer, nullptr);
        result.buffer = VK_NULL_HANDLE;
        return result;
    }

    vr = pfn_vkAllocateMemory(r.device_, &allocInfo, nullptr, &result.memory);
    if (vr != VK_SUCCESS) {
        vkLog().onError(vr, "createBuffer", "vkAllocateMemory");
        tracker().untrack(reinterpret_cast<uint64_t>(result.buffer));
        pfn_vkDestroyBuffer(r.device_, result.buffer, nullptr);
        result.buffer = VK_NULL_HANDLE;
        return result;
    }
    if (result.memory) {
        tracker().track(monix::vk::VulkanResourceType::DeviceMemory,
            reinterpret_cast<uint64_t>(result.memory), "VkBuffer.mem");
        memStats().onAllocate(result.memory, allocInfo.allocationSize, allocInfo.memoryTypeIndex);
    }

    vr = pfn_vkBindBufferMemory(r.device_, result.buffer, result.memory, 0);
    if (vr != VK_SUCCESS) {
        vkLog().onError(vr, "createBuffer", "vkBindBufferMemory");
        tracker().untrack(reinterpret_cast<uint64_t>(result.memory));
        pfn_vkFreeMemory(r.device_, result.memory, nullptr);
        tracker().untrack(reinterpret_cast<uint64_t>(result.buffer));
        pfn_vkDestroyBuffer(r.device_, result.buffer, nullptr);
        result.buffer = VK_NULL_HANDLE;
        result.memory = VK_NULL_HANDLE;
        return result;
    }
    result.size = size;

    if (props & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) {
        vr = pfn_vkMapMemory(r.device_, result.memory, 0, size, 0, &result.mapped);
        if (vr != VK_SUCCESS) {
            vkLog().onError(vr, "createBuffer", "vkMapMemory");
            result.mapped = nullptr;
        }
    }

    return result;
}

void vk_buf::destroyBuffer(VkCtx& ctx, VkBufferResource& buf) {
    auto& r = ctx.r;
    if (buf.mapped) {
        pfn_vkUnmapMemory(r.device_, buf.memory);
        buf.mapped = nullptr;
    }
    if (buf.memory) {
        tracker().untrack(reinterpret_cast<uint64_t>(buf.memory));
        memStats().onFree(buf.memory, buf.size, 0);
        pfn_vkFreeMemory(r.device_, buf.memory, nullptr);
    }
    if (buf.buffer) {
        tracker().untrack(reinterpret_cast<uint64_t>(buf.buffer));
        pfn_vkDestroyBuffer(r.device_, buf.buffer, nullptr);
    }
    buf = {};
}

void vk_buf::uploadBuffer(VkCtx&, VkBufferResource& dst, const void* data, VkDeviceSize size) {
    // R188-R190: report mapping failure
    if (!dst.mapped) {
        OutputDebugStringA("[VK] uploadBuffer: buffer not mapped, upload skipped\n");
        return;
    }
    // R192: validate data pointer
    if (data == nullptr) {
        OutputDebugStringA("[VK] uploadBuffer: data is null\n");
        return;
    }
    // R191/R193: validate size
    if (size == 0) return;
    if (size > dst.size) {
        OutputDebugStringA("[VK] uploadBuffer: size exceeds buffer capacity\n");
        return;
    }
    memcpy(dst.mapped, data, static_cast<size_t>(size));
}

bool vk_buf::createQuadBuffer(VkCtx& ctx) {
    auto& r = ctx.r;
    QuadVertex quadVerts[] = {
        {{ -1.0f, -1.0f }, { 0.0f, 1.0f }},
        {{  1.0f, -1.0f }, { 1.0f, 1.0f }},
        {{ -1.0f,  1.0f }, { 0.0f, 0.0f }},
        {{  1.0f,  1.0f }, { 1.0f, 0.0f }},
    };

    VkDeviceSize size = sizeof(quadVerts);
    r.quadVbo_ = createBuffer(ctx, size,
        VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    if (r.quadVbo_.buffer == VK_NULL_HANDLE) return false;

    if (!r.quadVbo_.mapped) {
        vk_buf::destroyBuffer(ctx, r.quadVbo_);
        return false;
    }

    uploadBuffer(ctx, r.quadVbo_, quadVerts, size);
    r.quadCreated_ = true;

    char dbg[128];
    sprintf_s(dbg, "[VK] createQuadBuffer: BL tex=(%.1f,%.1f) TL tex=(%.1f,%.1f)\n",
        quadVerts[0].texCoord[0], quadVerts[0].texCoord[1],
        quadVerts[2].texCoord[0], quadVerts[2].texCoord[1]);
    OutputDebugStringA(dbg);

    return true;
}
