#include "vk/pipeline/VkPipeline.hpp"
#include "vulkan_renderer.h"
#include "vk/vk_globals.hpp"
#include "renderer_vk/core/VkResultClassifier.hpp"
#include "renderer_vk/core/VulkanErrorLog.hpp"
#include "renderer_vk/core/VulkanResourceTracker.hpp"
#include "renderer_vk/core/VulkanPipelineManager.hpp"
#include "renderer_vk/core/VulkanUboValidator.hpp"

struct VkCtx {
    VulkanRenderer& r;
    VkDevice device() const { return r.device_; }
    bool shutdownRequested() const {
        return r.shutdownRequested_.load(std::memory_order_acquire);
    }
};

static monix::vk::VulkanErrorLog& vkLog() { return monix::vk::GlobalVulkanErrorLog(); }
static monix::vk::VulkanResourceTracker& tracker() { return monix::vk::GlobalResourceTracker(); }
static monix::vk::VulkanPipelineManager& pipeMgr() { return monix::vk::GlobalPipelineManager(); }

VkPipelineLayout vk_pipe::createPipelineLayout(VkCtx& ctx,
    std::span<const VkDescriptorSetLayout> descLayouts,
    std::span<const VkPushConstantRange> pushRanges) {
    VkPipelineLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layoutInfo.setLayoutCount = static_cast<uint32_t>(descLayouts.size());
    layoutInfo.pSetLayouts = descLayouts.data();
    layoutInfo.pushConstantRangeCount = static_cast<uint32_t>(pushRanges.size());
    layoutInfo.pPushConstantRanges = pushRanges.data();

    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkResult result = pfn_vkCreatePipelineLayout(ctx.device(), &layoutInfo, nullptr, &layout);
    if (result != VK_SUCCESS) {
        vkLog().onError(result, "createPipelineLayout", "VkPipelineLayout");
    } else if (layout) {
        tracker().track(monix::vk::VulkanResourceType::PipelineLayout,
            reinterpret_cast<uint64_t>(layout), "VkPipelineLayout");
    }
    return layout;
}

void vk_pipe::destroyPipelineLayout(VkCtx& ctx, VkPipelineLayout layout) {
    if (layout) {
        tracker().untrack(reinterpret_cast<uint64_t>(layout));
        pfn_vkDestroyPipelineLayout(ctx.device(), layout, nullptr);
    }
}

VkShaderModule vk_pipe::createShaderModule(VkCtx& ctx, std::span<const uint32_t> spirv, VkShaderStageFlagBits stage) {
    if (spirv.empty()) {
        OutputDebugStringA("[VK] createShaderModule: EMPTY spirv\n");
        return VK_NULL_HANDLE;
    }
    if (spirv.size() < 5) {
        OutputDebugStringA("[VK] createShaderModule: SPIR-V too small (< 5 words)\n");
        return VK_NULL_HANDLE;
    }
    if (spirv[0] != 0x07230203) {
        char buf[128];
        sprintf_s(buf, "[VK] createShaderModule: BAD magic 0x%08X (expected 0x07230203), size=%zu\n",
            spirv[0], spirv.size());
        OutputDebugStringA(buf);
        return VK_NULL_HANDLE;
    }
    if (ctx.shutdownRequested()) {
        OutputDebugStringA("[VK] createShaderModule: shutdown in progress, skipping\n");
        return VK_NULL_HANDLE;
    }
    VkShaderModuleCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    size_t codeSizeBytes = spirv.size() * sizeof(uint32_t);
    if (codeSizeBytes > 0x10000000) {
        OutputDebugStringA("[VK] createShaderModule: SPIR-V code size exceeds 256MB limit\n");
        return VK_NULL_HANDLE;
    }
    createInfo.codeSize = codeSizeBytes;
    createInfo.pCode = spirv.data();

    VkShaderModule mod = VK_NULL_HANDLE;
    if (ctx.shutdownRequested()) return VK_NULL_HANDLE;
    VkResult createResult = pfn_vkCreateShaderModule(ctx.device(), &createInfo, nullptr, &mod);

    char buf[128];
    sprintf_s(buf, "[VK] createShaderModule: result=%d, mod=%p\n", createResult, (void*)mod);
    OutputDebugStringA(buf);
    if (createResult == VK_SUCCESS && mod) {
        tracker().track(monix::vk::VulkanResourceType::ShaderModule,
            reinterpret_cast<uint64_t>(mod), "VkShaderModule");
        // R351-R360: register with pipeline manager
        pipeMgr().createShaderModule(ctx.device(), spirv.data(),
            static_cast<uint32_t>(codeSizeBytes), stage);
    }
    return mod;
}

void vk_pipe::destroyShaderModule(VkCtx& ctx, VkShaderModule mod) {
    if (mod) {
        pipeMgr().destroyShaderModule(ctx.device(), mod);
        tracker().untrack(reinterpret_cast<uint64_t>(mod));
        pfn_vkDestroyShaderModule(ctx.device(), mod, nullptr);
    }
}

VkPipeline vk_pipe::createGraphicsPipeline(VkCtx& ctx,
    std::span<const uint32_t> vertSpirv,
    std::span<const uint32_t> fragSpirv,
    VkPipelineLayout layout,
    VkFormat colorFormat,
    VkFormat depthFormat,
    bool hasBlend,
    VkVertexInputBindingDescription vertBinding,
    std::span<const VkVertexInputAttributeDescription> vertAttrs) {
    if (ctx.device() == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    if (layout == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    if (vertSpirv.empty() || fragSpirv.empty()) return VK_NULL_HANDLE;

    // R371-R380: validate SPIR-V magic and size before creating shader modules
    if (vertSpirv[0] != 0x07230203) {
        OutputDebugStringA("[VK] createGraphicsPipeline: invalid vert SPIR-V magic\n");
        return VK_NULL_HANDLE;
    }
    if (fragSpirv[0] != 0x07230203) {
        OutputDebugStringA("[VK] createGraphicsPipeline: invalid frag SPIR-V magic\n");
        return VK_NULL_HANDLE;
    }
    size_t vertBytes = vertSpirv.size() * sizeof(uint32_t);
    size_t fragBytes = fragSpirv.size() * sizeof(uint32_t);
    if (vertBytes > 0x10000000 || fragBytes > 0x10000000) {
        OutputDebugStringA("[VK] createGraphicsPipeline: SPIR-V too large\n");
        return VK_NULL_HANDLE;
    }

    // R381-R390: validate format is supported
    if (colorFormat == VK_FORMAT_UNDEFINED) {
        OutputDebugStringA("[VK] createGraphicsPipeline: colorFormat is UNDEFINED\n");
        return VK_NULL_HANDLE;
    }

    VkShaderModule vertMod = createShaderModule(ctx, vertSpirv, VK_SHADER_STAGE_VERTEX_BIT);
    VkShaderModule fragMod = createShaderModule(ctx, fragSpirv, VK_SHADER_STAGE_FRAGMENT_BIT);
    if (!vertMod || !fragMod) {
        destroyShaderModule(ctx, vertMod);
        destroyShaderModule(ctx, fragMod);
        return VK_NULL_HANDLE;
    }

    VkPipelineShaderStageCreateInfo vertStage{};
    vertStage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    vertStage.stage = VK_SHADER_STAGE_VERTEX_BIT;
    vertStage.module = vertMod;
    vertStage.pName = "main";

    VkPipelineShaderStageCreateInfo fragStage{};
    fragStage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    fragStage.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    fragStage.module = fragMod;
    fragStage.pName = "main";

    VkPipelineShaderStageCreateInfo stages[] = { vertStage, fragStage };

    VkPipelineVertexInputStateCreateInfo vertexInput{};
    vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    if (vertBinding.binding != 0 || vertBinding.stride != 0) {
        vertexInput.vertexBindingDescriptionCount = 1;
        vertexInput.pVertexBindingDescriptions = &vertBinding;
    }
    if (!vertAttrs.empty()) {
        vertexInput.vertexAttributeDescriptionCount = static_cast<uint32_t>(vertAttrs.size());
        vertexInput.pVertexAttributeDescriptions = vertAttrs.data();
    }

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    inputAssembly.primitiveRestartEnable = VK_FALSE;

    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.depthClampEnable = VK_FALSE;
    rasterizer.rasterizerDiscardEnable = VK_FALSE;
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.lineWidth = 1.0f;
    rasterizer.cullMode = VK_CULL_MODE_NONE;
    rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE;
    rasterizer.depthBiasEnable = VK_FALSE;

    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.sampleShadingEnable = VK_FALSE;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    colorBlendAttachment.colorWriteMask =
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    colorBlendAttachment.blendEnable = hasBlend ? VK_TRUE : VK_FALSE;
    if (hasBlend) {
        colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
        colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
        colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
    }

    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.logicOpEnable = VK_FALSE;
    colorBlending.attachmentCount = 1;
    colorBlending.pAttachments = &colorBlendAttachment;

    VkDynamicState dynamicStates[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = 2;
    dynamicState.pDynamicStates = dynamicStates;

    VkPipelineRenderingCreateInfo renderingInfo{};
    renderingInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    renderingInfo.colorAttachmentCount = 1;
    renderingInfo.pColorAttachmentFormats = &colorFormat;
    renderingInfo.depthAttachmentFormat = depthFormat;

    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.pNext = &renderingInfo;
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = stages;
    pipelineInfo.pVertexInputState = &vertexInput;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pColorBlendState = &colorBlending;
    pipelineInfo.pDynamicState = &dynamicState;
    pipelineInfo.layout = layout;
    pipelineInfo.renderPass = VK_NULL_HANDLE;

    VkPipeline pipeline = VK_NULL_HANDLE;

    // R361-R370: check pipeline cache before creation
    monix::vk::PipelineKey cacheKey = pipeMgr().makeKey(&pipelineInfo);
    pipeline = pipeMgr().findPipeline(cacheKey);
    if (pipeline) {
        // Cache hit — reuse existing pipeline
        destroyShaderModule(ctx, vertMod);
        destroyShaderModule(ctx, fragMod);
        return pipeline;
    }

    VkResult result = pfn_vkCreateGraphicsPipelines(ctx.device(), VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline);

    destroyShaderModule(ctx, vertMod);
    destroyShaderModule(ctx, fragMod);

    if (result != VK_SUCCESS) {
        vkLog().onError(result, "createGraphicsPipeline", "vkCreateGraphicsPipelines");
        return VK_NULL_HANDLE;
    }
    if (pipeline) {
        tracker().track(monix::vk::VulkanResourceType::Pipeline,
            reinterpret_cast<uint64_t>(pipeline), "VkPipeline");
        // R361-R370: register in pipeline cache
        pipeMgr().registerPipeline(cacheKey, pipeline, layout, 0);
    }
    return pipeline;
}

void vk_pipe::destroyPipeline(VkCtx& ctx, VkPipeline pipeline) {
    if (pipeline) {
        tracker().untrack(reinterpret_cast<uint64_t>(pipeline));
        pfn_vkDestroyPipeline(ctx.device(), pipeline, nullptr);
    }
}
