#pragma once

#include <cstdint>
#include <mutex>
#include <vector>
#include <string>
#include <unordered_map>

namespace monix::vk {

enum class UboFieldType : uint8_t {
    Float,
    Vec2,
    Vec3,
    Vec4,
    Int,
    IVec2,
    IVec3,
    IVec4,
    Mat2,
    Mat3,
    Mat4,
    Unknown
};

struct UboField {
    std::string name;
    UboFieldType type = UboFieldType::Unknown;
    uint32_t offset = 0;
    uint32_t size = 0;
    uint32_t arrayStride = 0;
    uint32_t arrayCount = 1;
};

struct UboLayout {
    std::string name;
    uint32_t version = 1;
    uint32_t totalSize = 0;
    std::vector<UboField> fields;
    bool valid = false;
};

struct UboVersionRecord {
    std::string name;
    uint32_t version = 0;
    uint32_t totalSize = 0;
    bool compatible = true;
};

class VulkanUboValidator {
public:
    static constexpr uint32_t kMaxUboLayouts = 64;
    static constexpr uint32_t kMaxPushConstantSize = 128;

    struct Stats {
        uint32_t totalLayouts = 0;
        uint32_t totalValidations = 0;
        uint32_t passed = 0;
        uint32_t failed = 0;
        uint32_t versionMismatches = 0;
    };

    bool registerLayout(const UboLayout& layout) {
        std::lock_guard lock(mtx_);
        if (layout.name.empty() || !layout.valid) return false;
        if (layout.totalSize == 0 || layout.totalSize > 65536) return false;

        for (auto& field : layout.fields) {
            if (!validateField(field)) return false;
        }

        layouts_[layout.name] = layout;
        versions_[layout.name] = {layout.name, layout.version, layout.totalSize, true};
        stats_.totalLayouts++;
        return true;
    }

    bool validateAgainstLayout(const std::string& layoutName,
                               const void* data, uint32_t dataSize) {
        std::lock_guard lock(mtx_);
        stats_.totalValidations++;

        auto it = layouts_.find(layoutName);
        if (it == layouts_.end()) {
            stats_.failed++;
            return false;
        }
        const auto& layout = it->second;

        if (dataSize < layout.totalSize) {
            stats_.failed++;
            return false;
        }
        if (data == nullptr) {
            stats_.failed++;
            return false;
        }

        for (auto& field : layout.fields) {
            if (field.offset + field.size > layout.totalSize) {
                stats_.failed++;
                return false;
            }
            if (field.offset % getAlignment(field.type) != 0) {
                stats_.failed++;
                return false;
            }
        }

        stats_.passed++;
        return true;
    }

    bool validatePushConstants(uint32_t offset, uint32_t size) {
        std::lock_guard lock(mtx_);
        stats_.totalValidations++;
        if (offset + size < offset) { stats_.failed++; return false; }
        if (offset + size > kMaxPushConstantSize) { stats_.failed++; return false; }
        if (offset % 4 != 0) { stats_.failed++; return false; }
        if (size % 4 != 0) { stats_.failed++; return false; }
        stats_.passed++;
        return true;
    }

    bool checkVersionCompatibility(const std::string& name, uint32_t version) const {
        std::lock_guard lock(mtx_);
        auto it = versions_.find(name);
        if (it == versions_.end()) return false;
        return it->second.version == version && it->second.compatible;
    }

    uint32_t getFieldOffset(const std::string& layoutName, const std::string& fieldName) const {
        std::lock_guard lock(mtx_);
        auto it = layouts_.find(layoutName);
        if (it == layouts_.end()) return UINT32_MAX;
        for (auto& field : it->second.fields) {
            if (field.name == fieldName) return field.offset;
        }
        return UINT32_MAX;
    }

    Stats getStats() const {
        std::lock_guard lock(mtx_);
        return stats_;
    }

    void clear() {
        std::lock_guard lock(mtx_);
        layouts_.clear();
        versions_.clear();
        stats_ = {};
    }

private:
    bool validateField(const UboField& field) const {
        if (field.name.empty()) return false;
        if (field.type == UboFieldType::Unknown) return false;
        if (field.size == 0) return false;
        uint32_t alignment = getAlignment(field.type);
        if (field.offset % alignment != 0) return false;
        return true;
    }

    static uint32_t getAlignment(UboFieldType type) {
        switch (type) {
            case UboFieldType::Float: return 4;
            case UboFieldType::Vec2: return 8;
            case UboFieldType::Vec3: return 16;
            case UboFieldType::Vec4: return 16;
            case UboFieldType::Int: return 4;
            case UboFieldType::IVec2: return 8;
            case UboFieldType::IVec3: return 16;
            case UboFieldType::IVec4: return 16;
            case UboFieldType::Mat2: return 8;
            case UboFieldType::Mat3: return 16;
            case UboFieldType::Mat4: return 16;
            default: return 4;
        }
    }

    mutable std::mutex mtx_;
    std::unordered_map<std::string, UboLayout> layouts_;
    std::unordered_map<std::string, UboVersionRecord> versions_;
    Stats stats_{};
};

inline VulkanUboValidator& GlobalUboValidator() {
    static VulkanUboValidator validator;
    return validator;
}

}
