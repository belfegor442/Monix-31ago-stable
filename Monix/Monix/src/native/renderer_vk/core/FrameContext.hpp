#pragma once

#include <cstdint>

namespace monix::vk {

enum class FrameState : uint8_t {
    Idle,
    Acquired,
    Recording,
    RenderEnded,
    Submitted,
    Presented,
    Aborted,
    Error
};

inline const char* FrameStateName(FrameState s) {
    switch (s) {
        case FrameState::Idle:       return "Idle";
        case FrameState::Acquired:   return "Acquired";
        case FrameState::Recording:  return "Recording";
        case FrameState::RenderEnded: return "RenderEnded";
        case FrameState::Submitted:  return "Submitted";
        case FrameState::Presented:  return "Presented";
        case FrameState::Aborted:    return "Aborted";
        case FrameState::Error:      return "Error";
        default:                     return "Unknown";
    }
}

struct FrameContext {
    uint32_t index = 0;
    FrameState state = FrameState::Idle;
    uint32_t imageIndex = 0;
    uint64_t acquireTimestampNs = 0;
    uint64_t submitTimestampNs = 0;
    uint64_t presentTimestampNs = 0;

    bool canRecord() const { return state == FrameState::Acquired; }
    bool canSubmit() const { return state == FrameState::Recording || state == FrameState::RenderEnded; }
    bool canPresent() const { return state == FrameState::Submitted; }

    bool transition(FrameState next) {
        if (!validTransition(state, next)) return false;
        state = next;
        return true;
    }

    static bool validTransition(FrameState from, FrameState to) {
        switch (from) {
            case FrameState::Idle:
                return to == FrameState::Acquired || to == FrameState::Error;
            case FrameState::Acquired:
                return to == FrameState::Recording || to == FrameState::Aborted || to == FrameState::Error;
            case FrameState::Recording:
                return to == FrameState::RenderEnded || to == FrameState::Aborted || to == FrameState::Error;
            case FrameState::RenderEnded:
                return to == FrameState::Submitted || to == FrameState::Aborted || to == FrameState::Error;
            case FrameState::Submitted:
                return to == FrameState::Presented || to == FrameState::Error;
            case FrameState::Presented:
                return to == FrameState::Idle || to == FrameState::Error;
            case FrameState::Aborted:
                return to == FrameState::Idle;
            case FrameState::Error:
                return to == FrameState::Idle;
            default:
                return false;
        }
    }
};

}
