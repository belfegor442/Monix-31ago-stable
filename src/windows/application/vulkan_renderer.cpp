// ============================================================================
// vulkan_renderer.cpp — Orchestrator for decomposed Vulkan modules
// ============================================================================

#include "vulkan_renderer.h"

#include "renderer_vk/vk/vk_globals.hpp"
#include "renderer_vk/vk/instance/VkInstance.hpp"
#include "renderer_vk/vk/device/VkDevice.hpp"
#include "renderer_vk/vk/swapchain/VkSwapchain.hpp"
#include "renderer_vk/vk/sync/VkSync.hpp"
#include "renderer_vk/vk/command/VkCommand.hpp"
#include "renderer_vk/vk/descriptor/VkDescriptor.hpp"
#include "renderer_vk/vk/buffer/VkBuffer.hpp"
#include "renderer_vk/vk/cmd/VkCmdRecording.hpp"
#include "renderer_vk/vk/screenshot/VkScreenshot.hpp"
#include "renderer_vk/vk/upload/VkUploadTexture.hpp"
#include "renderer_vk/vk/preset/VkPreset.hpp"
#include "renderer_vk/vk/validation/VkValidation.hpp"
#include "renderer_vk/vk/image/VkImage.hpp"
#include "renderer_vk/vk/sampler/VkSampler.hpp"
#include "renderer_vk/vk/pipeline/VkPipeline.hpp"
#include "renderer_vk/vk/memory/VkMemory.hpp"

#include <cassert>
#include <cstring>
#include <algorithm>

struct VkCtx { VulkanRenderer& r; };

static monix::vk::VulkanErrorLog& vkLog() { return monix::vk::GlobalVulkanErrorLog(); }
static monix::vk::VulkanResourceTracker& vkTracker() { return monix::vk::GlobalResourceTracker(); }
static monix::vk::DebugNaming& vkNaming() { return monix::vk::GlobalDebugNaming(); }
static monix::vk::VulkanFrameLifecycle& frameLifecycle() { return monix::vk::GlobalFrameLifecycle(); }

// ============================================================================
// PipelineKey
// ============================================================================
bool PipelineKey::operator==(const PipelineKey& o) const {
    return vertModuleHash == o.vertModuleHash &&
           fragModuleHash == o.fragModuleHash &&
           colorFormat == o.colorFormat &&
           depthFormat == o.depthFormat &&
           hasDepth == o.hasDepth &&
           hasBlend == o.hasBlend;
}

// ============================================================================
// Constructor / Destructor
// ============================================================================
VulkanRenderer::VulkanRenderer() = default;

VulkanRenderer::~VulkanRenderer() {
    shutdown();
}

// ============================================================================
// Validation helpers
// ============================================================================
bool VulkanRenderer::enableValidation() {
    if (initialized_) return false;
    requestValidation_ = true;
    return true;
}

void VulkanRenderer::addValidationMessage(ValidationMessage msg) {
    std::lock_guard<std::mutex> lock(validationMutex_);
    if (validationMessages_.size() < 5000) {
        validationMessages_.push_back(std::move(msg));
    }
}

std::vector<ValidationMessage> VulkanRenderer::takeValidationMessages() {
    std::lock_guard<std::mutex> lock(validationMutex_);
    return std::move(validationMessages_);
}

void VulkanRenderer::clearValidationMessages() {
    std::lock_guard<std::mutex> lock(validationMutex_);
    validationMessages_.clear();
}

uint32_t VulkanRenderer::validationErrorCount() const {
    std::lock_guard<std::mutex> lock(validationMutex_);
    uint32_t count = 0;
    for (auto& m : validationMessages_) {
        if (m.severity == VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) count++;
    }
    return count;
}

uint32_t VulkanRenderer::validationWarningCount() const {
    std::lock_guard<std::mutex> lock(validationMutex_);
    uint32_t count = 0;
    for (auto& m : validationMessages_) {
        if (m.severity == VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) count++;
    }
    return count;
}

uint32_t VulkanRenderer::validationCriticalCount() const {
    std::lock_guard<std::mutex> lock(validationMutex_);
    uint32_t count = 0;
    for (auto& m : validationMessages_) {
        if (m.severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) count++;
    }
    return count;
}

// ============================================================================
// initialize
// ============================================================================
bool VulkanRenderer::initialize(HWND hwnd, uint32_t width, uint32_t height) {
    if (initialized_) return true;

    auto failInitialization = [this]() {
        shutdown();
        initCtx_.state.store(monix::vk::InitState::Error, std::memory_order_release);
        return false;
    };

    hwnd_ = hwnd;
    VkCtx ctx{*this};
    vkLog().reset();

    // Load Vulkan DLL
    g_vkModule = LoadLibraryA("vulkan-1.dll");
    if (!g_vkModule) {
        vkLog().onError(VK_ERROR_INITIALIZATION_FAILED, "initialize", "LoadLibrary(vulkan-1.dll)");
        initCtx_.transition(monix::vk::InitState::Error);
        return failInitialization();
    }
    initCtx_.transition(monix::vk::InitState::DllLoaded);

    pfn_vkGetInstanceProcAddr =
        reinterpret_cast<PFN_vkGetInstanceProcAddr>(GetProcAddress(g_vkModule, "vkGetInstanceProcAddr"));
    pfn_vkGetDeviceProcAddr =
        reinterpret_cast<PFN_vkGetDeviceProcAddr>(GetProcAddress(g_vkModule, "vkGetDeviceProcAddr"));

    if (!pfn_vkGetInstanceProcAddr) {
        vkLog().onError(VK_ERROR_INITIALIZATION_FAILED, "initialize", "vkGetInstanceProcAddr");
        initCtx_.transition(monix::vk::InitState::Error);
        return failInitialization();
    }

    // Load global-level function pointers
    pfn_vkCreateInstance = reinterpret_cast<PFN_vkCreateInstance>(
        GetProcAddress(g_vkModule, "vkCreateInstance"));
    pfn_vkDestroyInstance = reinterpret_cast<PFN_vkDestroyInstance>(
        GetProcAddress(g_vkModule, "vkDestroyInstance"));
    pfn_vkCreateDevice = reinterpret_cast<PFN_vkCreateDevice>(
        GetProcAddress(g_vkModule, "vkCreateDevice"));
    pfn_vkEnumeratePhysicalDevices = reinterpret_cast<PFN_vkEnumeratePhysicalDevices>(
        GetProcAddress(g_vkModule, "vkEnumeratePhysicalDevices"));
    initCtx_.transition(monix::vk::InitState::GlobalFuncsLoaded);

    // Validate pfn_vkGetDeviceProcAddr (R007/R723)
    if (!pfn_vkGetDeviceProcAddr) {
        vkLog().onError(VK_ERROR_INITIALIZATION_FAILED, "initialize", "vkGetDeviceProcAddr");
        initCtx_.transition(monix::vk::InitState::Error);
        return failInitialization();
    }

    // Create instance
    if (!vk_inst::createInstance(ctx)) {
        initCtx_.transition(monix::vk::InitState::Error);
        return failInitialization();
    }
    vk_inst::loadInstanceFuncs(ctx);
    vkTracker().track(monix::vk::VulkanResourceType::Instance, reinterpret_cast<uint64_t>(instance_), "VkInstance");
    initCtx_.transition(monix::vk::InitState::InstanceCreated);
    initCtx_.transition(monix::vk::InitState::InstanceFuncsLoaded);

    // Create debug messenger
    if (validationEnabled_ && pfn_vkCreateDebugUtilsMessengerEXT) {
        VkDebugUtilsMessengerCreateInfoEXT dbgInfo{};
        dbgInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
        dbgInfo.messageSeverity =
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        dbgInfo.messageType =
            VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        dbgInfo.pfnUserCallback = reinterpret_cast<PFN_vkDebugUtilsMessengerCallbackEXT>(vk_val::debugCallback);
        dbgInfo.pUserData = this;

        VkResult dbgResult = pfn_vkCreateDebugUtilsMessengerEXT(instance_, &dbgInfo, nullptr, &debugMessenger_);
        if (dbgResult == VK_SUCCESS) {
            vkTracker().track(monix::vk::VulkanResourceType::DebugUtilsMessengerEXT,
                reinterpret_cast<uint64_t>(debugMessenger_), "VkDebugUtilsMessengerEXT");
        } else {
            vkLog().onError(dbgResult, "createDebugMessenger");
            debugMessenger_ = VK_NULL_HANDLE;
        }
    }

    // Create surface
    if (!vk_swap::createSurface(ctx, hwnd)) {
        initCtx_.transition(monix::vk::InitState::Error);
        return failInitialization();
    }
    vkTracker().track(monix::vk::VulkanResourceType::Surface, reinterpret_cast<uint64_t>(surface_), "VkSurfaceKHR");
    initCtx_.transition(monix::vk::InitState::SurfaceCreated);

    // Pick physical device
    if (!vk_inst::pickPhysicalDevice(ctx)) {
        initCtx_.transition(monix::vk::InitState::Error);
        return failInitialization();
    }
    initCtx_.transition(monix::vk::InitState::PhysicalDeviceSelected);

    // Create logical device
    if (!vk_dev::createLogicalDevice(ctx)) {
        initCtx_.transition(monix::vk::InitState::Error);
        return failInitialization();
    }
    vk_dev::loadDeviceFuncs(ctx);
    vkTracker().track(monix::vk::VulkanResourceType::Device, reinterpret_cast<uint64_t>(device_), "VkDevice");
    pfn_vkGetDeviceQueue(device_, graphicsFamily_, 0, &graphicsQueue_);
    pfn_vkGetDeviceQueue(device_, presentFamily_, 0, &presentQueue_);
    initCtx_.transition(monix::vk::InitState::DeviceCreated);
    initCtx_.transition(monix::vk::InitState::DeviceFuncsLoaded);

    // Initialize debug naming if available
    auto pfnSetDebugUtilsName = reinterpret_cast<PFN_vkSetDebugUtilsObjectNameEXT>(
        pfn_vkGetDeviceProcAddr(device_, "vkSetDebugUtilsObjectNameEXT"));
    if (pfnSetDebugUtilsName) {
        vkNaming().init(device_, pfnSetDebugUtilsName, nullptr);
    }

    // Create swapchain
    if (!vk_swap::createSwapchain(ctx, width, height)) {
        initCtx_.transition(monix::vk::InitState::Error);
        return failInitialization();
    }
    initCtx_.transition(monix::vk::InitState::SwapchainCreated);

    // Create sync objects
    if (!vk_sync::createSyncObjects(ctx)) {
        initCtx_.transition(monix::vk::InitState::Error);
        return failInitialization();
    }
    initCtx_.transition(monix::vk::InitState::SyncCreated);

    // Create command pool + buffers
    if (!vk_cmd::createCommandPool(ctx)) {
        initCtx_.transition(monix::vk::InitState::Error);
        return failInitialization();
    }
    initCtx_.transition(monix::vk::InitState::CommandPoolCreated);

    if (!vk_cmd::allocateCommandBuffers(ctx)) {
        initCtx_.transition(monix::vk::InitState::Error);
        return failInitialization();
    }
    initCtx_.transition(monix::vk::InitState::CommandBuffersAllocated);

    // Create descriptor pool
    if (!vk_desc::createDescriptorPool(ctx)) {
        initCtx_.transition(monix::vk::InitState::Error);
        return failInitialization();
    }
    initCtx_.transition(monix::vk::InitState::DescriptorPoolCreated);

    // Create full-screen quad
    if (!vk_buf::createQuadBuffer(ctx)) {
        initCtx_.transition(monix::vk::InitState::Error);
        return failInitialization();
    }
    initCtx_.transition(monix::vk::InitState::QuadBufferCreated);

    // Initialize frame contexts
    for (uint32_t i = 0; i < kMaxFramesInFlight; i++) {
        frames_[i].index = i;
        frames_[i].state = monix::vk::FrameState::Idle;
    }

    // Initialize architectural subsystems (R151-R830)
    monix::vk::GlobalMemoryAllocator().init(device_);
    monix::vk::GlobalGpuScheduler().init(device_, physDev_, graphicsFamily_);
    monix::vk::GlobalDescriptorManager().createPool(device_, 64);
    monix::vk::GlobalFrameLifecycle().clear();
    monix::vk::GlobalThreadManager().clear();
    monix::vk::GlobalOwnershipGraph().clear();
    monix::vk::GlobalQueueOwnershipTracker().clear();

    // New subsystems (R67-R150, R491-R502, R721-R736)
    monix::vk::GlobalImmediateOps().clear();
    monix::vk::GlobalResourceLifecycle().clear();
    monix::vk::GlobalShutdownManager().clear();
    monix::vk::GlobalStressTestHarness().setEnabled(false);
    monix::vk::GlobalDeviceLostRecovery().setConfig({});

    initialized_ = true;
    initCtx_.transition(monix::vk::InitState::FullyInitialized);
    return true;
}

// ============================================================================
// shutdown
// ============================================================================
void VulkanRenderer::shutdown() {
    VkCtx ctx{*this};
    if (!initialized_ && !g_vkModule && !instance_ && !device_) return;

    monix::vk::GlobalShutdownManager().beginShutdown();

    if (device_) {
        VkResult idleResult = pfn_vkDeviceWaitIdle(device_);
        if (idleResult != VK_SUCCESS) {
            vkLog().onError(idleResult, "shutdown", "vkDeviceWaitIdle");
            monix::vk::GlobalShutdownManager().reportError(idleResult);
        }
    }
    monix::vk::GlobalShutdownManager().advancePhase();

    // Phase 1: Destroy user resources
    if (quadCreated_) {
        vk_buf::destroyBuffer(ctx, quadVbo_);
        quadCreated_ = false;
    }

    if (screenshotStagingCreated_) {
        vk_buf::destroyBuffer(ctx, screenshotStaging_);
        screenshotStagingCreated_ = false;
    }

    if (uploadCreated_ || uploadStaging_.buffer || uploadStaging_.memory ||
        uploadImage_.image || uploadImage_.memory || uploadImage_.view) {
        vk_buf::destroyBuffer(ctx, uploadStaging_);
        vk_img::destroyImage(ctx, uploadImage_);
        uploadCreated_ = false;
    }
    monix::vk::GlobalShutdownManager().advancePhase();

    // Phase 2: Destroy descriptor pool (invalidates all descriptor sets)
    if (descPool_) {
        pfn_vkDestroyDescriptorPool(device_, descPool_, nullptr);
        vkTracker().untrack(reinterpret_cast<uint64_t>(descPool_));
        descPool_ = VK_NULL_HANDLE;
    }
    monix::vk::GlobalShutdownManager().advancePhase();

    // Phase 3: Destroy command pool (invalidates all command buffers)
    if (cmdPool_) {
        pfn_vkDestroyCommandPool(device_, cmdPool_, nullptr);
        vkTracker().untrack(reinterpret_cast<uint64_t>(cmdPool_));
        cmdPool_ = VK_NULL_HANDLE;
    }
    monix::vk::GlobalShutdownManager().advancePhase();

    // Phase 4: Destroy sync objects
    if (syncCreated_) {
        for (uint32_t i = 0; i < kMaxFramesInFlight; i++) {
            if (imageAvailableSem_[i]) {
                pfn_vkDestroySemaphore(device_, imageAvailableSem_[i], nullptr);
                vkTracker().untrack(reinterpret_cast<uint64_t>(imageAvailableSem_[i]));
            }
            if (renderFinishedSem_[i]) {
                pfn_vkDestroySemaphore(device_, renderFinishedSem_[i], nullptr);
                vkTracker().untrack(reinterpret_cast<uint64_t>(renderFinishedSem_[i]));
            }
            if (inFlightFences_[i]) {
                pfn_vkDestroyFence(device_, inFlightFences_[i], nullptr);
                vkTracker().untrack(reinterpret_cast<uint64_t>(inFlightFences_[i]));
            }
        }
        syncCreated_ = false;
    }
    monix::vk::GlobalShutdownManager().advancePhase();

    // Phase 5: Destroy swapchain
    vk_swap::destroySwapchain(ctx);
    monix::vk::GlobalShutdownManager().advancePhase();

    // Phase 6: Destroy debug messenger
    if (debugMessenger_) {
        pfn_vkDestroyDebugUtilsMessengerEXT(instance_, debugMessenger_, nullptr);
        vkTracker().untrack(reinterpret_cast<uint64_t>(debugMessenger_));
        debugMessenger_ = VK_NULL_HANDLE;
    }
    monix::vk::GlobalShutdownManager().advancePhase();

    // Phase 7: Destroy surface
    if (surface_) {
        pfn_vkDestroySurfaceKHR(instance_, surface_, nullptr);
        vkTracker().untrack(reinterpret_cast<uint64_t>(surface_));
        surface_ = VK_NULL_HANDLE;
    }
    monix::vk::GlobalShutdownManager().advancePhase();

    // Phase 8: Request shader thread shutdown with proper ordering (R729-R732)
    shutdownRequested_.store(true, std::memory_order_release);
    {
        constexpr int kThreadWaitMs = 30000;
        auto deadline = GetTickCount64() + kThreadWaitMs;
        while (pendingShaderThreads_.load(std::memory_order_acquire) > 0 && GetTickCount64() < deadline) {
            Sleep(50);
        }
        int remaining = pendingShaderThreads_.load(std::memory_order_acquire);
        if (remaining > 0) {
            char buf[128];
            sprintf_s(buf, "[VK] shutdown: %d shader threads still running after %d ms\n",
                      remaining, kThreadWaitMs);
            OutputDebugStringA(buf);
        }
    }

    // Phase 9: Destroy descriptor pools BEFORE device
    if (device_) {
        monix::vk::GlobalDescriptorManager().destroyAllPools(device_);
    }

    // Phase 10: Destroy device
    if (device_) {
        auto leaks = vkTracker().leakReport();
        if (!leaks.empty()) {
            char buf[256];
            sprintf_s(buf, "[VK] shutdown: %zu resource leaks detected\n", leaks.size());
            OutputDebugStringA(buf);
        }
        monix::vk::GlobalResourceLifecycle().onDeviceLost();
        pfn_vkDestroyDevice(device_, nullptr);
        vkTracker().untrack(reinterpret_cast<uint64_t>(device_));
        device_ = VK_NULL_HANDLE;
    }
    monix::vk::GlobalShutdownManager().advancePhase();

    // Phase 10: Destroy instance
    if (instance_) {
        pfn_vkDestroyInstance(instance_, nullptr);
        vkTracker().untrack(reinterpret_cast<uint64_t>(instance_));
        instance_ = VK_NULL_HANDLE;
    }
    monix::vk::GlobalShutdownManager().advancePhase();

    if (g_vkModule) {
        FreeLibrary(g_vkModule);
        g_vkModule = nullptr;
    }

    // Reset frame contexts and trackers
    for (uint32_t i = 0; i < kMaxFramesInFlight; i++) {
        frames_[i] = monix::vk::FrameContext{};
        frames_[i].index = i;
    }
    swapchainCtx_ = monix::vk::SwapchainContext{};
    monix::vk::GlobalSyncTracker().clear();
    monix::vk::GlobalImageLayoutTracker().clear();

    // Shutdown architectural subsystems (R151-R830)
    monix::vk::GlobalThreadManager().requestShutdown();
    monix::vk::GlobalThreadManager().joinAll();
    monix::vk::GlobalThreadManager().clear();
    monix::vk::GlobalMemoryAllocator().shutdown();
    monix::vk::GlobalGpuScheduler().shutdown();
    monix::vk::GlobalPipelineManager().clear();
    monix::vk::GlobalPresetManager().clear();
    monix::vk::GlobalUploadManager().clear();
    monix::vk::GlobalScreenshotManager().clear();
    monix::vk::GlobalFrameLifecycle().clear();
    monix::vk::GlobalOwnershipGraph().clear();
    monix::vk::GlobalQueueOwnershipTracker().clear();
    monix::vk::GlobalUboValidator().clear();
    monix::vk::GlobalImmediateOps().clear();
    monix::vk::GlobalResourceLifecycle().clear();
    monix::vk::GlobalShutdownManager().clear();
    monix::vk::GlobalStressTestHarness().clearResults();
    monix::vk::GlobalDeviceLostRecovery().clear();

    monix::vk::GlobalShutdownManager().advancePhase();

    initialized_ = false;
    initCtx_.state.store(monix::vk::InitState::Uninitialized, std::memory_order_release);
}

// ============================================================================
// beginFrame
// ============================================================================
bool VulkanRenderer::beginFrame(uint32_t width, uint32_t height) {
    if (!initialized_ || frameActive_) return false;

    // R503-R510: check frame lifecycle abort state
    if (frameLifecycle().isAborted()) return false;

    auto& frame = frames_[currentFrame_];
    // A new frame starts from Idle (or recovers from terminal states).
    // canRecord() is Acquired-only and is for after vkAcquireNextImageKHR,
    // not at the top of beginFrame — requiring it here made every frame fail.
    if (frame.state == monix::vk::FrameState::Error ||
        frame.state == monix::vk::FrameState::Aborted ||
        frame.state == monix::vk::FrameState::Presented) {
        frame.transition(monix::vk::FrameState::Idle);
    }
    if (frame.state != monix::vk::FrameState::Idle) return false;

// Fences are created VK_FENCE_CREATE_SIGNALED_BIT.
// WAIT first (signaled by previous vkQueueSubmit or initial create).
// RESET only AFTER a successful acquire — resetting earlier left the fence
// unsignaled when acquire failed (OUT_OF_DATE) with nothing pending to signal
// it → next vkWaitForFences timed out → lifecycle aborted permanently.
VkResult fenceResult = pfn_vkWaitForFences(device_, 1, &inFlightFences_[currentFrame_], VK_TRUE, 1000000000ULL);
if (fenceResult == VK_TIMEOUT) {
    vkLog().onError(fenceResult, "beginFrame", "vkWaitForFences", currentFrame_);
    frameLifecycle().onFenceTimeout();
    return false;
}
if (fenceResult == VK_ERROR_DEVICE_LOST) {
    frameLifecycle().onDeviceLost();
    return false;
}
if (fenceResult != VK_SUCCESS) {
    vkLog().onError(fenceResult, "beginFrame", "vkWaitForFences", currentFrame_);
    return false;
}

    VkResult acquireResult = pfn_vkAcquireNextImageKHR(
        device_, swapchain_, UINT64_MAX,
        imageAvailableSem_[currentFrame_], VK_NULL_HANDLE,
        &currentImageIndex_);

    if (acquireResult == VK_ERROR_OUT_OF_DATE_KHR || acquireResult == VK_SUBOPTIMAL_KHR) {
        if (acquireResult == VK_ERROR_OUT_OF_DATE_KHR)
            vkLog().onError(acquireResult, "beginFrame", "vkAcquireNextImageKHR", currentFrame_);
        // SUBOPTIMAL: swapchain does not match surface (e.g. after WM_SIZE).
        // Stale swapchainExtent_ desyncs the blit → black bars / offset content.
        // Recreate before recording this frame; next frame acquires a fresh image.
        VkCtx ctx{*this};
        vk_swap::resize(ctx, width, height);
        // Transient condition: clear any prior abort so the next frame can run.
        frameLifecycle().clear();
        return false;
    }
    if (acquireResult != VK_SUCCESS) {
        vkLog().onError(acquireResult, "beginFrame", "vkAcquireNextImageKHR", currentFrame_);
        return false;
    }

    // Safe to reset only now: we will record + submit below, and submit signals
    // the fence. If anything fails after this point, re-signal below or via
    // present()'s error path.
    VkResult resetResult = pfn_vkResetFences(device_, 1, &inFlightFences_[currentFrame_]);
    if (resetResult != VK_SUCCESS) {
        vkLog().onError(resetResult, "beginFrame", "vkResetFences", currentFrame_);
        return false;
    }

    frame.imageIndex = currentImageIndex_;
    frame.transition(monix::vk::FrameState::Acquired);

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    VkResult beginResult = pfn_vkBeginCommandBuffer(cmdBuffers_[currentFrame_], &beginInfo);
    if (beginResult != VK_SUCCESS) {
        vkLog().onError(beginResult, "beginFrame", "vkBeginCommandBuffer", currentFrame_);
        frame.transition(monix::vk::FrameState::Error);
        // Fence was reset above but nothing will submit it — re-signal so the
        // next beginFrame's wait does not time out.
        pfn_vkQueueSubmit(graphicsQueue_, 0, nullptr, inFlightFences_[currentFrame_]);
        return false;
    }


    frame.transition(monix::vk::FrameState::Recording);
    frameActive_ = true;
    return true;
}

// ============================================================================
// endFrame
// ============================================================================
void VulkanRenderer::endFrame() {
    if (!frameActive_) return;

    auto& frame = frames_[currentFrame_];
    VkCtx ctx{*this};

    if (screenshot_.pending && screenshot_.width > 0 && screenshot_.height > 0 && !screenshotCopied_) {
        vk_ss::ensureScreenshotStaging(ctx, screenshot_.width, screenshot_.height);
        VkImage swapImg = currentSwapchainImage();
        if (swapImg) {
            vk_rec::cmdTransitionImage(ctx, swapImg,
                VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            VkImageResource swapchainRes{};
            swapchainRes.image = swapImg;
            vk_rec::cmdCopyImageToBuffer(ctx, swapchainRes, screenshotStaging_, screenshot_.width, screenshot_.height);
            vk_rec::cmdTransitionImage(ctx, swapImg,
                VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
            screenshotCopied_ = true;
        }
    }

    VkResult endResult = pfn_vkEndCommandBuffer(cmdBuffers_[currentFrame_]);
    if (endResult != VK_SUCCESS) {
        vkLog().onError(endResult, "endFrame", "vkEndCommandBuffer", currentFrame_);
        frame.transition(monix::vk::FrameState::Error);
        frameActive_ = false;

        // The frame fence was reset in beginFrame. Consume the acquired-image
        // semaphore, signal the render-finished semaphore, and present the
        // unchanged image so neither semaphore nor fence is left stranded.
        VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        VkSubmitInfo recoverySubmit{};
        recoverySubmit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        recoverySubmit.waitSemaphoreCount = 1;
        recoverySubmit.pWaitSemaphores = &imageAvailableSem_[currentFrame_];
        recoverySubmit.pWaitDstStageMask = &waitStage;
        recoverySubmit.signalSemaphoreCount = 1;
        recoverySubmit.pSignalSemaphores = &renderFinishedSem_[currentFrame_];

        VkResult recoveryResult = pfn_vkQueueSubmit(
            graphicsQueue_, 1, &recoverySubmit, inFlightFences_[currentFrame_]);
        if (recoveryResult != VK_SUCCESS) {
            vkLog().onError(recoveryResult, "endFrame", "fence recovery vkQueueSubmit", currentFrame_);
            VkResult fenceOnlyResult = pfn_vkQueueSubmit(
                graphicsQueue_, 0, nullptr, inFlightFences_[currentFrame_]);
            if (fenceOnlyResult != VK_SUCCESS) {
                vkLog().onError(fenceOnlyResult, "endFrame", "empty fence recovery vkQueueSubmit", currentFrame_);
            }
            return;
        }

        VkPresentInfoKHR recoveryPresent{};
        recoveryPresent.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        recoveryPresent.waitSemaphoreCount = 1;
        recoveryPresent.pWaitSemaphores = &renderFinishedSem_[currentFrame_];
        recoveryPresent.swapchainCount = 1;
        recoveryPresent.pSwapchains = &swapchain_;
        recoveryPresent.pImageIndices = &currentImageIndex_;
        VkResult presentResult = pfn_vkQueuePresentKHR(presentQueue_, &recoveryPresent);
        if (presentResult != VK_SUCCESS && presentResult != VK_SUBOPTIMAL_KHR) {
            vkLog().onError(presentResult, "endFrame", "fence recovery vkQueuePresentKHR", currentFrame_);
        }
        currentFrame_ = (currentFrame_ + 1) % kMaxFramesInFlight;
        return;
    }

    frame.transition(monix::vk::FrameState::RenderEnded);
    frameActive_ = false;
}

// ============================================================================
// present
// ============================================================================
void VulkanRenderer::present() {
    auto& frame = frames_[currentFrame_];
    if (frame.state != monix::vk::FrameState::RenderEnded) return;

    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = &imageAvailableSem_[currentFrame_];
    submitInfo.pWaitDstStageMask = &waitStage;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &cmdBuffers_[currentFrame_];
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = &renderFinishedSem_[currentFrame_];

    VkResult submitResult = pfn_vkQueueSubmit(graphicsQueue_, 1, &submitInfo, inFlightFences_[currentFrame_]);
    if (submitResult != VK_SUCCESS) {
        vkLog().onError(submitResult, "present", "vkQueueSubmit", currentFrame_);
        if (submitResult == VK_ERROR_DEVICE_LOST) {
            frameLifecycle().onDeviceLost();
        }
        frame.transition(monix::vk::FrameState::Error);
        // Fence was reset in beginFrame; re-signal so the next wait does not time out.
        pfn_vkQueueSubmit(graphicsQueue_, 0, nullptr, inFlightFences_[currentFrame_]);
        return;
    }

    frame.transition(monix::vk::FrameState::Submitted);
    // Successful submit: reset consecutive timeout counter.
    frameLifecycle().endFrame();
    frameLifecycle().beginFrame(currentFrame_);

    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = &renderFinishedSem_[currentFrame_];
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = &swapchain_;
    presentInfo.pImageIndices = &currentImageIndex_;

    VkResult presentResult = pfn_vkQueuePresentKHR(presentQueue_, &presentInfo);
    if (presentResult != VK_SUCCESS && presentResult != VK_SUBOPTIMAL_KHR) {
        vkLog().onError(presentResult, "present", "vkQueuePresentKHR", currentFrame_);
    }

    frame.transition(monix::vk::FrameState::Presented);
    frame.transition(monix::vk::FrameState::Idle);
    currentFrame_ = (currentFrame_ + 1) % kMaxFramesInFlight;
}

// ============================================================================
// waitForIdle
// ============================================================================
void VulkanRenderer::waitForIdle() {
    if (device_) {
        pfn_vkDeviceWaitIdle(device_);
    }
}

// ============================================================================
// Delegate methods — forward to decomposition modules
// ============================================================================
VkImageView VulkanRenderer::currentSwapchainView() const {
    if (currentImageIndex_ < swapchainImageViews_.size()) {
        return swapchainImageViews_[currentImageIndex_];
    }
    return VK_NULL_HANDLE;
}

VkImage VulkanRenderer::currentSwapchainImage() const {
    if (currentImageIndex_ < swapchainImages_.size()) {
        return swapchainImages_[currentImageIndex_];
    }
    return VK_NULL_HANDLE;
}

VkCommandBuffer VulkanRenderer::currentCommandBuffer() const {
    if (currentFrame_ < cmdBuffers_.size()) {
        return cmdBuffers_[currentFrame_];
    }
    return VK_NULL_HANDLE;
}

std::string VulkanRenderer::getVendor() const {
    VkCtx ctx{const_cast<VulkanRenderer&>(*this)};
    return vk_inst::getVendor(ctx);
}

std::string VulkanRenderer::getRenderer() const {
    VkCtx ctx{const_cast<VulkanRenderer&>(*this)};
    return vk_inst::getRenderer(ctx);
}

std::string VulkanRenderer::getVersion() const {
    VkCtx ctx{const_cast<VulkanRenderer&>(*this)};
    return vk_inst::getVersion(ctx);
}

void VulkanRenderer::requestScreenshot(uint32_t w, uint32_t h) {
    VkCtx ctx{*this};
    vk_ss::requestScreenshot(ctx, w, h);
}

std::vector<uint8_t> VulkanRenderer::takeScreenshot() {
    return std::move(screenshot_.pixels);
}

void VulkanRenderer::finalizeScreenshot() {
    VkCtx ctx{*this};
    vk_ss::finalizeScreenshot(ctx);
}

void VulkanRenderer::recordScreenshotCopy() {
    VkCtx ctx{*this};
    vk_ss::executeScreenshotCopy(ctx, screenshot_.width, screenshot_.height);
}

bool VulkanRenderer::uploadTexture(const void* bgraPixels, uint32_t w, uint32_t h) {
    VkCtx ctx{*this};
    return vk_upl::uploadTexture(ctx, bgraPixels, w, h);
}

bool VulkanRenderer::uploadTextureToImage(const void* bgraPixels, uint32_t w, uint32_t h, bool blitToSwapchain) {
    VkCtx ctx{*this};
    return vk_upl::uploadTextureToImage(ctx, bgraPixels, w, h, blitToSwapchain);
}

void VulkanRenderer::resize(uint32_t width, uint32_t height) {
    VkCtx ctx{*this};
    vk_swap::resize(ctx, width, height);
}

// Resource creation delegates
VkImageResource VulkanRenderer::createImage(uint32_t w, uint32_t h, VkFormat fmt,
                                             bool renderTarget, bool cpuReadable) {
    VkCtx ctx{*this};
    return vk_img::createImage(ctx, w, h, fmt, renderTarget, cpuReadable);
}

void VulkanRenderer::destroyImage(VkImageResource& img) {
    VkCtx ctx{*this};
    vk_img::destroyImage(ctx, img);
}

VkSamplerResource VulkanRenderer::createSampler(VkFilter minFilter, VkFilter magFilter,
                                                  VkSamplerAddressMode wrapS, VkSamplerAddressMode wrapT,
                                                  float borderColorR, float borderColorG,
                                                  float borderColorB, float borderColorA) {
    VkCtx ctx{*this};
    return vk_smp::createSampler(ctx, minFilter, magFilter, wrapS, wrapT,
                                  borderColorR, borderColorG, borderColorB, borderColorA);
}

void VulkanRenderer::destroySampler(VkSamplerResource& s) {
    VkCtx ctx{*this};
    vk_smp::destroySampler(ctx, s);
}

VkBufferResource VulkanRenderer::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage,
                                               VkMemoryPropertyFlags props) {
    VkCtx ctx{*this};
    return vk_buf::createBuffer(ctx, size, usage, props);
}

void VulkanRenderer::destroyBuffer(VkBufferResource& buf) {
    VkCtx ctx{*this};
    vk_buf::destroyBuffer(ctx, buf);
}

void VulkanRenderer::uploadBuffer(VkBufferResource& dst, const void* data, VkDeviceSize size) {
    VkCtx ctx{*this};
    vk_buf::uploadBuffer(ctx, dst, data, size);
}

VkDescriptorSetLayout VulkanRenderer::createDescriptorSetLayout(
    std::span<const VkDescriptorSetLayoutBinding> bindings) {
    VkCtx ctx{*this};
    return vk_desc::createDescriptorSetLayout(ctx, bindings);
}

void VulkanRenderer::destroyDescriptorSetLayout(VkDescriptorSetLayout layout) {
    VkCtx ctx{*this};
    vk_desc::destroyDescriptorSetLayout(ctx, layout);
}

VkDescriptorSet VulkanRenderer::allocateDescriptorSet(VkDescriptorSetLayout layout) {
    VkCtx ctx{*this};
    return vk_desc::allocateDescriptorSet(ctx, layout);
}

void VulkanRenderer::updateDescriptorSetTexture(VkDescriptorSet set, uint32_t binding,
                                                  VkImageView view, VkSampler sampler,
                                                  VkImageLayout layout) {
    VkCtx ctx{*this};
    vk_desc::updateDescriptorSetTexture(ctx, set, binding, view, sampler, layout);
}

void VulkanRenderer::updateDescriptorSetUniform(VkDescriptorSet set, uint32_t binding,
                                                  VkBuffer buffer, VkDeviceSize range) {
    VkCtx ctx{*this};
    vk_desc::updateDescriptorSetUniform(ctx, set, binding, buffer, range);
}

VkPipelineLayout VulkanRenderer::createPipelineLayout(
    std::span<const VkDescriptorSetLayout> descLayouts,
    std::span<const VkPushConstantRange> pushRanges) {
    VkCtx ctx{*this};
    return vk_pipe::createPipelineLayout(ctx, descLayouts, pushRanges);
}

void VulkanRenderer::destroyPipelineLayout(VkPipelineLayout layout) {
    VkCtx ctx{*this};
    vk_pipe::destroyPipelineLayout(ctx, layout);
}

VkPipeline VulkanRenderer::createGraphicsPipeline(
    std::span<const uint32_t> vertSpirv,
    std::span<const uint32_t> fragSpirv,
    VkPipelineLayout layout,
    VkFormat colorFormat,
    VkFormat depthFormat,
    bool hasBlend,
    VkVertexInputBindingDescription vertBinding,
    std::span<const VkVertexInputAttributeDescription> vertAttrs) {
    VkCtx ctx{*this};
    return vk_pipe::createGraphicsPipeline(ctx, vertSpirv, fragSpirv, layout,
                                            colorFormat, depthFormat, hasBlend,
                                            vertBinding, vertAttrs);
}

void VulkanRenderer::destroyPipeline(VkPipeline pipeline) {
    VkCtx ctx{*this};
    vk_pipe::destroyPipeline(ctx, pipeline);
}

VkShaderModule VulkanRenderer::createShaderModule(std::span<const uint32_t> spirv) {
    VkCtx ctx{*this};
    return vk_pipe::createShaderModule(ctx, spirv);
}

void VulkanRenderer::destroyShaderModule(VkShaderModule mod) {
    VkCtx ctx{*this};
    vk_pipe::destroyShaderModule(ctx, mod);
}

void VulkanRenderer::cmdBeginRendering(VkImageView colorTarget, uint32_t w, uint32_t h,
                                        VkClearValue clear) {
    VkCtx ctx{*this};
    vk_rec::cmdBeginRendering(ctx, colorTarget, w, h, clear);
}

void VulkanRenderer::cmdEndRendering() {
    VkCtx ctx{*this};
    vk_rec::cmdEndRendering(ctx);
}

void VulkanRenderer::cmdBindPipeline(VkPipeline pipeline, VkPipelineLayout layout) {
    VkCtx ctx{*this};
    vk_rec::cmdBindPipeline(ctx, pipeline, layout);
}

void VulkanRenderer::cmdBindDescriptorSet(VkPipelineLayout layout, VkDescriptorSet set, uint32_t setIdx) {
    VkCtx ctx{*this};
    vk_rec::cmdBindDescriptorSet(ctx, layout, set, setIdx);
}

void VulkanRenderer::cmdBindVertexBuffer(VkBufferResource& buf) {
    VkCtx ctx{*this};
    vk_rec::cmdBindVertexBuffer(ctx, buf);
}

void VulkanRenderer::cmdSetViewport(uint32_t w, uint32_t h) {
    VkCtx ctx{*this};
    vk_rec::cmdSetViewport(ctx, w, h);
}

void VulkanRenderer::cmdSetScissor(uint32_t w, uint32_t h) {
    VkCtx ctx{*this};
    vk_rec::cmdSetScissor(ctx, w, h);
}

void VulkanRenderer::cmdPushConstants(VkPipelineLayout layout, VkShaderStageFlags stage,
                                       uint32_t offset, uint32_t size, const void* data) {
    VkCtx ctx{*this};
    vk_rec::cmdPushConstants(ctx, layout, stage, offset, size, data);
}

void VulkanRenderer::cmdDraw(uint32_t vertexCount, uint32_t firstVertex) {
    VkCtx ctx{*this};
    vk_rec::cmdDraw(ctx, vertexCount, firstVertex);
}

void VulkanRenderer::cmdBlitImage(VkImageResource& src, VkImageResource& dst,
                                   uint32_t srcW, uint32_t srcH, uint32_t dstW, uint32_t dstH) {
    VkCtx ctx{*this};
    vk_rec::cmdBlitImage(ctx, src, dst, srcW, srcH, dstW, dstH);
}

void VulkanRenderer::cmdCopyImageToBuffer(VkImageResource& src, VkBufferResource& dst,
                                           uint32_t w, uint32_t h) {
    VkCtx ctx{*this};
    vk_rec::cmdCopyImageToBuffer(ctx, src, dst, w, h);
}

void VulkanRenderer::cmdCopyBufferToImage(VkBufferResource& src, VkImageResource& dst,
                                           uint32_t w, uint32_t h) {
    VkCtx ctx{*this};
    vk_rec::cmdCopyBufferToImage(ctx, src, dst, w, h);
}

void VulkanRenderer::cmdTransitionLayout(VkImageResource& img, VkImageLayout newLayout) {
    VkCtx ctx{*this};
    vk_rec::cmdTransitionLayout(ctx, img, newLayout);
}

void VulkanRenderer::cmdTransitionImage(VkImage img, VkImageLayout oldLayout, VkImageLayout newLayout,
                                         VkImageSubresourceRange range) {
    VkCtx ctx{*this};
    vk_rec::cmdTransitionImage(ctx, img, oldLayout, newLayout, range);
}

void VulkanRenderer::drawFullScreenQuad() {
    VkCtx ctx{*this};
    vk_rec::drawFullScreenQuad(ctx);
}

bool VulkanRenderer::loadPreset(uint32_t width, uint32_t height,
    const std::vector<std::vector<uint32_t>>& vertSpvs,
    const std::vector<std::vector<uint32_t>>& fragSpvs,
    const std::vector<uint32_t>& samplerCounts,
    const std::vector<uint32_t>& pushSizes,
    const std::vector<VkFormat>& rtFormats,
    const std::vector<std::vector<float>>& pushDefaultsList,
    const std::vector<uint32_t>& uboSizes) {
    VkCtx ctx{*this};
    std::vector<uint32_t> rtFormatsU32(rtFormats.begin(), rtFormats.end());
    return vk_preset::loadPreset(ctx, width, height, vertSpvs, fragSpvs,
                                   samplerCounts, pushSizes, rtFormatsU32,
                                   pushDefaultsList, uboSizes);
}

bool VulkanRenderer::loadPresetReflection(uint32_t width, uint32_t height,
    const std::vector<std::vector<uint32_t>>& vertSpvs,
    const std::vector<std::vector<uint32_t>>& fragSpvs,
    const std::vector<uint32_t>& pushSizes,
    const std::vector<VkFormat>& rtFormats,
    const std::vector<std::vector<float>>& pushDefaultsList,
    const std::vector<uint32_t>& uboSizes,
    const std::vector<std::vector<SamplerBindingInfo>>& perPassSamplerBindings) {
    VkCtx ctx{*this};
    std::vector<uint32_t> rtFormatsU32(rtFormats.begin(), rtFormats.end());
    std::vector<std::vector<PresetSamplerBinding>> samplerBindings;
    samplerBindings.reserve(perPassSamplerBindings.size());
    for (auto& passBindings : perPassSamplerBindings) {
        std::vector<PresetSamplerBinding> converted;
        converted.reserve(passBindings.size());
        for (auto& b : passBindings) {
            converted.push_back({b.binding, b.samplerName});
        }
        samplerBindings.push_back(std::move(converted));
    }
    return vk_preset::loadPresetReflection(ctx, width, height, vertSpvs, fragSpvs,
                                             pushSizes, rtFormatsU32, pushDefaultsList,
                                             uboSizes, samplerBindings);
}

void VulkanRenderer::destroyPreset() {
    VkCtx ctx{*this};
    vk_preset::destroyPreset(ctx);
}

bool VulkanRenderer::renderPreset(uint32_t width, uint32_t height) {
    VkCtx ctx{*this};
    return vk_preset::renderPreset(ctx, width, height);
}

bool VulkanRenderer::blitAppContentOverPreset(uint32_t width, uint32_t height) {
    VkCtx ctx{*this};
    return vk_preset::blitAppContentOverPreset(ctx, width, height);
}

uint32_t VulkanRenderer::findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags props) {
    VkCtx ctx{*this};
    return vk_mem::findMemoryType(ctx, typeFilter, props);
}

bool VulkanRenderer::allocateImageMemory(VkImage image, VkMemoryPropertyFlags props, VkDeviceMemory* outMem) {
    VkCtx ctx{*this};
    return vk_mem::allocateImageMemory(ctx, image, props, outMem);
}

bool VulkanRenderer::transitionImageLayoutImmediate(VkImage img, VkImageLayout oldLayout, VkImageLayout newLayout) {
    VkCtx ctx{*this};
    return vk_cmd::transitionImageLayoutImmediate(ctx, img, oldLayout, newLayout);
}
