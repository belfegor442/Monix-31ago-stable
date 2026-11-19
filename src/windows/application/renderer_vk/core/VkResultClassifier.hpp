#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "vulkan-headers/vulkan.h"

namespace monix::vk {

enum class VkResultClass : uint8_t {
    Success,
    Warning,
    ErrorRecoverable,
    ErrorFatal,
    ErrorDeviceLost,
    ErrorOutOfMemory,
    ErrorOutOfDate,
    ErrorSuboptimal,
    Error_EXTENSIONNotPresent,
    Error_LayerNotPresent,
    Error_FEATURENotPresent,
    Unknown
};

inline VkResultClass ClassifyVkResult(VkResult r) {
    switch (r) {
        case VK_SUCCESS:                              return VkResultClass::Success;
        case VK_NOT_READY:                            return VkResultClass::Warning;
        case VK_TIMEOUT:                              return VkResultClass::Warning;
        case VK_EVENT_SET:                            return VkResultClass::Success;
        case VK_EVENT_RESET:                          return VkResultClass::Warning;
        case VK_INCOMPLETE:                           return VkResultClass::Warning;
        case VK_ERROR_OUT_OF_HOST_MEMORY:             return VkResultClass::ErrorOutOfMemory;
        case VK_ERROR_OUT_OF_DEVICE_MEMORY:           return VkResultClass::ErrorOutOfMemory;
        case VK_ERROR_INITIALIZATION_FAILED:          return VkResultClass::ErrorFatal;
        case VK_ERROR_DEVICE_LOST:                    return VkResultClass::ErrorDeviceLost;
        case VK_ERROR_MEMORY_MAP_FAILED:              return VkResultClass::ErrorRecoverable;
        case VK_ERROR_LAYER_NOT_PRESENT:              return VkResultClass::Error_LayerNotPresent;
        case VK_ERROR_EXTENSION_NOT_PRESENT:          return VkResultClass::Error_EXTENSIONNotPresent;
        case VK_ERROR_FEATURE_NOT_PRESENT:            return VkResultClass::Error_FEATURENotPresent;
        case VK_ERROR_INCOMPATIBLE_DRIVER:            return VkResultClass::ErrorFatal;
        case VK_ERROR_TOO_MANY_OBJECTS:               return VkResultClass::ErrorRecoverable;
        case VK_ERROR_FORMAT_NOT_SUPPORTED:           return VkResultClass::ErrorFatal;
        case VK_ERROR_FRAGMENTED_POOL:                return VkResultClass::ErrorRecoverable;
        case VK_ERROR_UNKNOWN:                        return VkResultClass::ErrorFatal;
        case VK_ERROR_OUT_OF_POOL_MEMORY:             return VkResultClass::ErrorOutOfMemory;
        case VK_ERROR_INVALID_EXTERNAL_HANDLE:        return VkResultClass::ErrorRecoverable;
        case VK_ERROR_FRAGMENTATION:                  return VkResultClass::ErrorRecoverable;
        case VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS: return VkResultClass::ErrorRecoverable;
        case VK_ERROR_SURFACE_LOST_KHR:              return VkResultClass::ErrorFatal;
        case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR:      return VkResultClass::ErrorFatal;
        case VK_SUBOPTIMAL_KHR:                       return VkResultClass::ErrorSuboptimal;
        case VK_ERROR_OUT_OF_DATE_KHR:               return VkResultClass::ErrorOutOfDate;
        case VK_ERROR_INCOMPATIBLE_DISPLAY_KHR:      return VkResultClass::ErrorFatal;
        case VK_ERROR_VALIDATION_FAILED_EXT:          return VkResultClass::ErrorRecoverable;
        case VK_ERROR_INVALID_SHADER_NV:              return VkResultClass::ErrorFatal;
        case VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT: return VkResultClass::ErrorRecoverable;
        default:                                          return VkResultClass::Unknown;
    }
}

inline bool VkResultIsSuccess(VkResult r) {
    return ClassifyVkResult(r) == VkResultClass::Success;
}

inline bool VkResultIsFatal(VkResult r) {
    auto c = ClassifyVkResult(r);
    return c == VkResultClass::ErrorFatal || c == VkResultClass::ErrorDeviceLost;
}

inline bool VkResultIsRecoverable(VkResult r) {
    auto c = ClassifyVkResult(r);
    return c == VkResultClass::ErrorRecoverable || c == VkResultClass::Warning;
}

struct VkError {
    VkResult result = VK_SUCCESS;
    VkResultClass classification = VkResultClass::Success;
    std::string_view operation;
    std::string_view resource;
    uint32_t frameIndex = 0;
    uint64_t timestampNs = 0;

    bool ok() const { return classification == VkResultClass::Success || classification == VkResultClass::Warning; }
    bool isFatal() const { return classification == VkResultClass::ErrorFatal || classification == VkResultClass::ErrorDeviceLost; }
    bool isOutOfMemory() const { return classification == VkResultClass::ErrorOutOfMemory; }
    bool isOutOfDate() const { return classification == VkResultClass::ErrorOutOfDate; }
    bool isDeviceLost() const { return classification == VkResultClass::ErrorDeviceLost; }

    static const char* VkResultString(VkResult r) {
        switch (r) {
            case VK_SUCCESS: return "VK_SUCCESS";
            case VK_NOT_READY: return "VK_NOT_READY";
            case VK_TIMEOUT: return "VK_TIMEOUT";
            case VK_EVENT_SET: return "VK_EVENT_SET";
            case VK_EVENT_RESET: return "VK_EVENT_RESET";
            case VK_INCOMPLETE: return "VK_INCOMPLETE";
            case VK_ERROR_OUT_OF_HOST_MEMORY: return "VK_ERROR_OUT_OF_HOST_MEMORY";
            case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
            case VK_ERROR_INITIALIZATION_FAILED: return "VK_ERROR_INITIALIZATION_FAILED";
            case VK_ERROR_DEVICE_LOST: return "VK_ERROR_DEVICE_LOST";
            case VK_ERROR_MEMORY_MAP_FAILED: return "VK_ERROR_MEMORY_MAP_FAILED";
            case VK_ERROR_LAYER_NOT_PRESENT: return "VK_ERROR_LAYER_NOT_PRESENT";
            case VK_ERROR_EXTENSION_NOT_PRESENT: return "VK_ERROR_EXTENSION_NOT_PRESENT";
            case VK_ERROR_FEATURE_NOT_PRESENT: return "VK_ERROR_FEATURE_NOT_PRESENT";
            case VK_ERROR_INCOMPATIBLE_DRIVER: return "VK_ERROR_INCOMPATIBLE_DRIVER";
            case VK_ERROR_TOO_MANY_OBJECTS: return "VK_ERROR_TOO_MANY_OBJECTS";
            case VK_ERROR_FORMAT_NOT_SUPPORTED: return "VK_ERROR_FORMAT_NOT_SUPPORTED";
            case VK_ERROR_FRAGMENTED_POOL: return "VK_ERROR_FRAGMENTED_POOL";
            case VK_ERROR_UNKNOWN: return "VK_ERROR_UNKNOWN";
            case VK_ERROR_OUT_OF_POOL_MEMORY: return "VK_ERROR_OUT_OF_POOL_MEMORY";
            case VK_ERROR_INVALID_EXTERNAL_HANDLE: return "VK_ERROR_INVALID_EXTERNAL_HANDLE";
            case VK_ERROR_FRAGMENTATION: return "VK_ERROR_FRAGMENTATION";
            case VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS: return "VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS";
            case VK_ERROR_SURFACE_LOST_KHR: return "VK_ERROR_SURFACE_LOST_KHR";
            case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR: return "VK_ERROR_NATIVE_WINDOW_IN_USE_KHR";
            case VK_SUBOPTIMAL_KHR: return "VK_SUBOPTIMAL_KHR";
            case VK_ERROR_OUT_OF_DATE_KHR: return "VK_ERROR_OUT_OF_DATE_KHR";
            case VK_ERROR_INCOMPATIBLE_DISPLAY_KHR: return "VK_ERROR_INCOMPATIBLE_DISPLAY_KHR";
            case VK_ERROR_VALIDATION_FAILED_EXT: return "VK_ERROR_VALIDATION_FAILED_EXT";
            case VK_ERROR_INVALID_SHADER_NV: return "VK_ERROR_INVALID_SHADER_NV";
            case VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT: return "VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT";
            default: return "VK_UNKNOWN";
        }
    }

    std::string message() const {
        std::string msg = "[VK] ";
        msg += operation;
        if (!resource.empty()) {
            msg += " on ";
            msg += resource;
        }
        msg += " failed: ";
        msg += VkResultString(result);
        return msg;
    }
};

inline VkError MakeVkError(VkResult r, std::string_view op, std::string_view res = "", uint32_t frame = 0) {
    return VkError{
        r,
        ClassifyVkResult(r),
        op,
        res,
        frame,
        0
    };
}

#define VK_CHECK_OP(ctx, result, op, resource) \
    do { \
        VkResult _vr = (result); \
        if (_vr != VK_SUCCESS) { \
            auto _err = monix::vk::MakeVkError(_vr, op, resource); \
            if (_err.isFatal()) { \
                /* fatal: log and return false */ \
                OutputDebugStringA(_err.message().c_str()); \
                return false; \
            } else if (_err.isOutOfDate()) { \
                /* out-of-date: signal resize needed */ \
                return false; \
            } else if (_vr != VK_SUCCESS) { \
                /* recoverable: log warning but continue */ \
                OutputDebugStringA(_err.message().c_str()); \
            } \
        } \
    } while(0)

#define VK_CHECK_RETURN(ctx, result, op, resource) \
    do { \
        VkResult _vr = (result); \
        if (_vr != VK_SUCCESS) { \
            auto _err = monix::vk::MakeVkError(_vr, op, resource); \
            OutputDebugStringA(_err.message().c_str()); \
            return {}; \
        } \
    } while(0)

}
