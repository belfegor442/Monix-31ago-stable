#pragma once

#include <cstdint>
#include <string>
#include <mutex>
#include <unordered_map>

#include "vulkan-headers/vulkan.h"

namespace monix::vk {

class DebugNaming {
public:
    using SetObjectNameFn = PFN_vkSetDebugUtilsObjectNameEXT;
    using SetObjectTagFn = PFN_vkSetDebugUtilsObjectTagEXT;

    void init(VkDevice device, SetObjectNameFn setName, SetObjectTagFn setTag) {
        std::lock_guard lock(mtx_);
        device_ = device;
        setObjectName_ = setName;
        setObjectTag_ = setTag;
    }

    void nameObject(VkObjectType objectType, uint64_t objectHandle, const char* name) {
        std::lock_guard lock(mtx_);
        if (!setObjectName_ || !device_ || !name) return;

        VkDebugUtilsObjectNameInfoEXT nameInfo{};
        nameInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
        nameInfo.objectType = objectType;
        nameInfo.objectHandle = objectHandle;
        nameInfo.pObjectName = name;
        setObjectName_(device_, &nameInfo);

        objectNames_[objectHandle] = name;
    }

    void tagObject(VkObjectType objectType, uint64_t objectHandle, uint64_t tagName, const void* tagData, size_t tagSize) {
        std::lock_guard lock(mtx_);
        if (!setObjectTag_ || !device_) return;

        VkDebugUtilsObjectTagInfoEXT tagInfo{};
        tagInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_TAG_INFO_EXT;
        tagInfo.objectType = objectType;
        tagInfo.objectHandle = objectHandle;
        tagInfo.tagName = tagName;
        tagInfo.tagSize = tagSize;
        tagInfo.pTag = tagData;
        setObjectTag_(device_, &tagInfo);
    }

    std::string getName(uint64_t handle) const {
        std::lock_guard lock(mtx_);
        auto it = objectNames_.find(handle);
        return (it != objectNames_.end()) ? it->second : "";
    }

    size_t namedObjectCount() const {
        std::lock_guard lock(mtx_);
        return objectNames_.size();
    }

    void clear() {
        std::lock_guard lock(mtx_);
        objectNames_.clear();
    }

private:
    mutable std::mutex mtx_;
    VkDevice device_ = VK_NULL_HANDLE;
    SetObjectNameFn setObjectName_ = nullptr;
    SetObjectTagFn setObjectTag_ = nullptr;
    std::unordered_map<uint64_t, std::string> objectNames_;
};

inline DebugNaming& GlobalDebugNaming() {
    static DebugNaming naming;
    return naming;
}

}
