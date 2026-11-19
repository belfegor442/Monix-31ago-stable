#pragma once

#include <cstdint>
#include <atomic>

namespace monix::vk {

enum class InitState : uint8_t {
    Uninitialized,
    DllLoaded,
    GlobalFuncsLoaded,
    InstanceCreated,
    InstanceFuncsLoaded,
    DebugMessengerCreated,
    SurfaceCreated,
    PhysicalDeviceSelected,
    DeviceCreated,
    DeviceFuncsLoaded,
    SwapchainCreated,
    SyncCreated,
    CommandPoolCreated,
    CommandBuffersAllocated,
    DescriptorPoolCreated,
    QuadBufferCreated,
    FullyInitialized,
    Error
};

inline const char* InitStateName(InitState s) {
    switch (s) {
        case InitState::Uninitialized:         return "Uninitialized";
        case InitState::DllLoaded:             return "DllLoaded";
        case InitState::GlobalFuncsLoaded:     return "GlobalFuncsLoaded";
        case InitState::InstanceCreated:       return "InstanceCreated";
        case InitState::InstanceFuncsLoaded:   return "InstanceFuncsLoaded";
        case InitState::DebugMessengerCreated: return "DebugMessengerCreated";
        case InitState::SurfaceCreated:        return "SurfaceCreated";
        case InitState::PhysicalDeviceSelected:return "PhysicalDeviceSelected";
        case InitState::DeviceCreated:         return "DeviceCreated";
        case InitState::DeviceFuncsLoaded:     return "DeviceFuncsLoaded";
        case InitState::SwapchainCreated:      return "SwapchainCreated";
        case InitState::SyncCreated:           return "SyncCreated";
        case InitState::CommandPoolCreated:    return "CommandPoolCreated";
        case InitState::CommandBuffersAllocated:return "CommandBuffersAllocated";
        case InitState::DescriptorPoolCreated: return "DescriptorPoolCreated";
        case InitState::QuadBufferCreated:     return "QuadBufferCreated";
        case InitState::FullyInitialized:      return "FullyInitialized";
        case InitState::Error:                 return "Error";
        default:                               return "Unknown";
    }
}

struct InitContext {
    std::atomic<InitState> state{InitState::Uninitialized};
    bool rollbackRequired = false;

    bool canTransitionTo(InitState next) const {
        auto current = state.load(std::memory_order_relaxed);
        switch (current) {
            case InitState::Uninitialized:
                return next == InitState::DllLoaded || next == InitState::Error;
            case InitState::DllLoaded:
                return next == InitState::GlobalFuncsLoaded || next == InitState::Error;
            case InitState::GlobalFuncsLoaded:
                return next == InitState::InstanceCreated || next == InitState::Error;
            case InitState::InstanceCreated:
                return next == InitState::InstanceFuncsLoaded || next == InitState::Error;
            case InitState::InstanceFuncsLoaded:
                return next == InitState::DebugMessengerCreated || next == InitState::SurfaceCreated || next == InitState::Error;
            case InitState::DebugMessengerCreated:
                return next == InitState::SurfaceCreated || next == InitState::Error;
            case InitState::SurfaceCreated:
                return next == InitState::PhysicalDeviceSelected || next == InitState::Error;
            case InitState::PhysicalDeviceSelected:
                return next == InitState::DeviceCreated || next == InitState::Error;
            case InitState::DeviceCreated:
                return next == InitState::DeviceFuncsLoaded || next == InitState::Error;
            case InitState::DeviceFuncsLoaded:
                return next == InitState::SwapchainCreated || next == InitState::Error;
            case InitState::SwapchainCreated:
                return next == InitState::SyncCreated || next == InitState::Error;
            case InitState::SyncCreated:
                return next == InitState::CommandPoolCreated || next == InitState::Error;
            case InitState::CommandPoolCreated:
                return next == InitState::CommandBuffersAllocated || next == InitState::Error;
            case InitState::CommandBuffersAllocated:
                return next == InitState::DescriptorPoolCreated || next == InitState::Error;
            case InitState::DescriptorPoolCreated:
                return next == InitState::QuadBufferCreated || next == InitState::Error;
            case InitState::QuadBufferCreated:
                return next == InitState::FullyInitialized || next == InitState::Error;
            case InitState::FullyInitialized:
                return false;
            case InitState::Error:
                return next == InitState::Uninitialized;
            default:
                return false;
        }
    }

    bool transition(InitState next) {
        if (!canTransitionTo(next)) return false;
        state.store(next, std::memory_order_release);
        return true;
    }

    bool isFullyInitialized() const {
        return state.load(std::memory_order_acquire) == InitState::FullyInitialized;
    }

    bool hasError() const {
        return state.load(std::memory_order_acquire) == InitState::Error;
    }
};

}
