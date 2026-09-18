#include "renderer_vk/core/VkResultClassifier.hpp"
#include "renderer_vk/core/VulkanErrorLog.hpp"
#include "renderer_vk/core/VulkanResourceTracker.hpp"
#include "renderer_vk/core/FrameContext.hpp"
#include "renderer_vk/core/SwapchainContext.hpp"
#include "renderer_vk/core/DebugNaming.hpp"
int main() {
    using namespace monix::vk;
    auto c = ClassifyVkResult(VK_SUCCESS);
    (void)c;
    VulkanErrorLog log;
    log.onError(VK_ERROR_DEVICE_LOST, "test");
    VulkanResourceTracker tracker;
    tracker.track(VulkanResourceType::Buffer, 42, "test_buf");
    FrameContext fc;
    fc.transition(FrameState::Acquired);
    SwapchainContext sc;
    sc.transition(SwapchainState::SurfaceCreated);
    DebugNaming dn;
    return 0;
}
