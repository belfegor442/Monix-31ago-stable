#pragma once

#include <cstdint>
#include <mutex>
#include <vector>
#include <unordered_map>
#include <unordered_set>

namespace monix::vk {

enum class ResourceOwner : uint8_t {
    None,
    Cpu,
    GpuGraphics,
    GpuTransfer,
    GpuCompute,
    Shared
};

struct ResourceNode {
    uint64_t id = 0;
    ResourceOwner owner = ResourceOwner::None;
    std::string debugName;
    bool alive = true;
    uint32_t refCount = 0;
};

struct OwnershipEdge {
    uint64_t fromId = 0;
    uint64_t toId = 0;
    uint32_t weight = 1;
};

class VulkanOwnershipGraph {
public:
    struct Stats {
        uint32_t totalNodes = 0;
        uint32_t aliveNodes = 0;
        uint32_t totalEdges = 0;
        uint32_t orphanNodes = 0;
    };

    void addNode(uint64_t id, ResourceOwner owner, const char* name = "") {
        std::lock_guard lock(mtx_);
        ResourceNode node{};
        node.id = id;
        node.owner = owner;
        node.debugName = name ? name : "";
        node.alive = true;
        nodes_[id] = node;
        stats_.totalNodes++;
        stats_.aliveNodes++;
    }

    void removeNode(uint64_t id) {
        std::lock_guard lock(mtx_);
        auto it = nodes_.find(id);
        if (it != nodes_.end()) {
            it->second.alive = false;
            if (stats_.aliveNodes > 0) stats_.aliveNodes--;
        }
        edges_.erase(id);
        for (auto& [from, tos] : edges_) {
            tos.erase(id);
        }
    }

    void addEdge(uint64_t fromId, uint64_t toId, uint32_t weight = 1) {
        std::lock_guard lock(mtx_);
        edges_[fromId][toId] = weight;
        stats_.totalEdges++;
    }

    void transferOwnership(uint64_t id, ResourceOwner newOwner) {
        std::lock_guard lock(mtx_);
        auto it = nodes_.find(id);
        if (it != nodes_.end()) {
            it->second.owner = newOwner;
        }
    }

    ResourceOwner getOwner(uint64_t id) const {
        std::lock_guard lock(mtx_);
        auto it = nodes_.find(id);
        if (it != nodes_.end()) return it->second.owner;
        return ResourceOwner::None;
    }

    void incrementRef(uint64_t id) {
        std::lock_guard lock(mtx_);
        auto it = nodes_.find(id);
        if (it != nodes_.end()) it->second.refCount++;
    }

    void decrementRef(uint64_t id) {
        std::lock_guard lock(mtx_);
        auto it = nodes_.find(id);
        if (it != nodes_.end() && it->second.refCount > 0) it->second.refCount--;
    }

    uint32_t getRefCount(uint64_t id) const {
        std::lock_guard lock(mtx_);
        auto it = nodes_.find(id);
        if (it != nodes_.end()) return it->second.refCount;
        return 0;
    }

    std::vector<uint64_t> getDependents(uint64_t id) const {
        std::lock_guard lock(mtx_);
        std::vector<uint64_t> result;
        auto it = edges_.find(id);
        if (it != edges_.end()) {
            for (auto& [toId, weight] : it->second) {
                result.push_back(toId);
            }
        }
        return result;
    }

    std::vector<uint64_t> getDependencies(uint64_t id) const {
        std::lock_guard lock(mtx_);
        std::vector<uint64_t> result;
        for (auto& [fromId, tos] : edges_) {
            if (tos.count(id)) result.push_back(fromId);
        }
        return result;
    }

    bool hasCycles() const {
        std::lock_guard lock(mtx_);
        std::unordered_set<uint64_t> visited;
        std::unordered_set<uint64_t> stack;
        for (auto& [id, node] : nodes_) {
            if (node.alive && !visited.count(id)) {
                if (hasCycleDFS(id, visited, stack)) return true;
            }
        }
        return false;
    }

    std::vector<uint64_t> topologicalSort() const {
        std::lock_guard lock(mtx_);
        std::vector<uint64_t> result;
        std::unordered_set<uint64_t> visited;
        for (auto& [id, node] : nodes_) {
            if (node.alive && !visited.count(id)) {
                topoSortDFS(id, visited, result);
            }
        }
        std::reverse(result.begin(), result.end());
        return result;
    }

    Stats getStats() const {
        std::lock_guard lock(mtx_);
        Stats s = stats_;
        s.orphanNodes = 0;
        for (auto& [id, node] : nodes_) {
            if (node.alive && !node.refCount && edges_.find(id) == edges_.end()) {
                s.orphanNodes++;
            }
        }
        return s;
    }

    void clear() {
        std::lock_guard lock(mtx_);
        nodes_.clear();
        edges_.clear();
        stats_ = {};
    }

private:
    bool hasCycleDFS(uint64_t id, std::unordered_set<uint64_t>& visited,
                     std::unordered_set<uint64_t>& stack) const {
        visited.insert(id);
        stack.insert(id);
        auto it = edges_.find(id);
        if (it != edges_.end()) {
            for (auto& [toId, weight] : it->second) {
                if (!visited.count(toId)) {
                    if (hasCycleDFS(toId, visited, stack)) return true;
                } else if (stack.count(toId)) {
                    return true;
                }
            }
        }
        stack.erase(id);
        return false;
    }

    void topoSortDFS(uint64_t id, std::unordered_set<uint64_t>& visited,
                     std::vector<uint64_t>& result) const {
        visited.insert(id);
        auto it = edges_.find(id);
        if (it != edges_.end()) {
            for (auto& [toId, weight] : it->second) {
                if (!visited.count(toId)) {
                    topoSortDFS(toId, visited, result);
                }
            }
        }
        result.push_back(id);
    }

    mutable std::mutex mtx_;
    std::unordered_map<uint64_t, ResourceNode> nodes_;
    std::unordered_map<uint64_t, std::unordered_map<uint64_t, uint32_t>> edges_;
    Stats stats_{};
};

inline VulkanOwnershipGraph& GlobalOwnershipGraph() {
    static VulkanOwnershipGraph graph;
    return graph;
}

}
