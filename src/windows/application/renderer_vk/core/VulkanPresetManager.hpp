#pragma once

#include <cstdint>
#include <mutex>
#include <vector>
#include <string>
#include <unordered_map>
#include <functional>

namespace monix::vk {

struct PresetParameter {
    std::string name;
    float minValue = 0.0f;
    float maxValue = 1.0f;
    float defaultValue = 0.5f;
    float currentValue = 0.5f;
    bool isExposed = true;
};

struct PresetSchema {
    std::string name;
    std::string version = "1.0.0";
    std::vector<PresetParameter> parameters;
    bool valid = false;
};

struct PresetRecord {
    std::string name;
    std::string schemaVersion;
    std::unordered_map<std::string, float> values;
    bool valid = false;
    uint64_t version = 0;
};

class VulkanPresetManager {
public:
    static constexpr uint32_t kMaxPresets = 128;

    struct Stats {
        uint32_t totalSchemas = 0;
        uint32_t totalPresets = 0;
        uint32_t validationErrors = 0;
        uint64_t totalVersions = 0;
    };

    bool registerSchema(const PresetSchema& schema) {
        std::lock_guard lock(mtx_);
        if (schema.name.empty() || !schema.valid) {
            stats_.validationErrors++;
            return false;
        }
        schemas_[schema.name] = schema;
        stats_.totalSchemas++;
        return true;
    }

    bool validatePreset(const std::string& schemaName,
                        const std::unordered_map<std::string, float>& values) const {
        std::lock_guard lock(mtx_);
        auto schemaIt = schemas_.find(schemaName);
        if (schemaIt == schemas_.end()) {
            const_cast<VulkanPresetManager*>(this)->stats_.validationErrors++;
            return false;
        }
        const auto& schema = schemaIt->second;
        for (auto& [name, value] : values) {
            bool found = false;
            for (auto& param : schema.parameters) {
                if (param.name == name) {
                    if (value < param.minValue || value > param.maxValue) {
                        const_cast<VulkanPresetManager*>(this)->stats_.validationErrors++;
                        return false;
                    }
                    found = true;
                    break;
                }
            }
            if (!found) {
                const_cast<VulkanPresetManager*>(this)->stats_.validationErrors++;
                return false;
            }
        }
        return true;
    }

    bool createPreset(const std::string& name, const std::string& schemaName,
                      const std::unordered_map<std::string, float>& values) {
        std::lock_guard lock(mtx_);
        if (!validatePresetLocked(schemaName, values)) return false;

        PresetRecord rec{};
        rec.name = name;
        rec.schemaVersion = schemaName;
        rec.values = values;
        rec.valid = true;
        rec.version = nextVersion_++;
        presets_[name] = rec;
        stats_.totalPresets++;
        stats_.totalVersions = nextVersion_;
        return true;
    }

    bool updatePreset(const std::string& name,
                      const std::unordered_map<std::string, float>& values) {
        std::lock_guard lock(mtx_);
        auto it = presets_.find(name);
        if (it == presets_.end() || !it->second.valid) return false;

        auto merged = it->second.values;
        for (auto& [k, v] : values) merged[k] = v;

        if (!validatePresetLocked(it->second.schemaVersion, merged)) return false;

        it->second.values = merged;
        it->second.version = nextVersion_++;
        stats_.totalVersions = nextVersion_;
        return true;
    }

    float getParameterValue(const std::string& presetName, const std::string& paramName) const {
        std::lock_guard lock(mtx_);
        auto it = presets_.find(presetName);
        if (it == presets_.end()) return 0.0f;
        auto pit = it->second.values.find(paramName);
        if (pit != it->second.values.end()) return pit->second;
        return 0.0f;
    }

    Stats getStats() const {
        std::lock_guard lock(mtx_);
        return stats_;
    }

    void clear() {
        std::lock_guard lock(mtx_);
        schemas_.clear();
        presets_.clear();
        stats_ = {};
        nextVersion_ = 1;
    }

private:
    bool validatePresetLocked(const std::string& schemaName,
                               const std::unordered_map<std::string, float>& values) const {
        auto schemaIt = schemas_.find(schemaName);
        if (schemaIt == schemas_.end()) {
            const_cast<VulkanPresetManager*>(this)->stats_.validationErrors++;
            return false;
        }
        const auto& schema = schemaIt->second;
        for (auto& [name, value] : values) {
            bool found = false;
            for (auto& param : schema.parameters) {
                if (param.name == name) {
                    if (value < param.minValue || value > param.maxValue) {
                        const_cast<VulkanPresetManager*>(this)->stats_.validationErrors++;
                        return false;
                    }
                    found = true;
                    break;
                }
            }
            if (!found) {
                const_cast<VulkanPresetManager*>(this)->stats_.validationErrors++;
                return false;
            }
        }
        return true;
    }

    mutable std::mutex mtx_;
    std::unordered_map<std::string, PresetSchema> schemas_;
    std::unordered_map<std::string, PresetRecord> presets_;
    Stats stats_{};
    uint64_t nextVersion_ = 1;
};

inline VulkanPresetManager& GlobalPresetManager() {
    static VulkanPresetManager manager;
    return manager;
}

}
