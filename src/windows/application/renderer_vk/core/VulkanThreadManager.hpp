#pragma once

#include <cstdint>
#include <mutex>
#include <atomic>
#include <vector>
#include <thread>
#include <functional>
#include <condition_variable>
#include <queue>

namespace monix::vk {

enum class WorkerState : uint8_t {
    Idle,
    Running,
    ShutdownRequested,
    ShutdownComplete
};

struct WorkerThread {
    uint32_t id = 0;
    std::thread handle;
    WorkerState state = WorkerState::Idle;
    std::function<void()> task;
    bool hasTask = false;
};

class VulkanThreadManager {
public:
    static constexpr uint32_t kMaxWorkerThreads = 8;
    static constexpr uint32_t kShutdownTimeoutMs = 5000;

    struct Stats {
        uint32_t totalThreadsCreated = 0;
        uint32_t activeThreads = 0;
        uint32_t tasksSubmitted = 0;
        uint32_t tasksCompleted = 0;
        uint32_t tasksFailed = 0;
        bool shutdownRequested = false;
        bool quiescent = false;
    };

    uint32_t spawnWorker(std::function<void()> task) {
        std::lock_guard lock(mtx_);
        if (workers_.size() >= kMaxWorkerThreads) return 0;
        if (shutdownRequested_) return 0;

        WorkerThread worker{};
        worker.id = nextId_++;
        worker.task = std::move(task);
        worker.hasTask = true;
        worker.state = WorkerState::Running;
        worker.handle = std::thread([this, id = worker.id]() {
            runWorker(id);
        });

        workers_.push_back(std::move(worker));
        stats_.totalThreadsCreated++;
        stats_.activeThreads++;
        stats_.tasksSubmitted++;
        return workers_.back().id;
    }

    void requestShutdown() {
        std::lock_guard lock(mtx_);
        shutdownRequested_ = true;
        stats_.shutdownRequested = true;
        for (auto& w : workers_) {
            if (w.state == WorkerState::Running) {
                w.state = WorkerState::ShutdownRequested;
            }
        }
        cv_.notify_all();
    }

    bool waitForQuiescence(uint32_t timeoutMs = kShutdownTimeoutMs) {
        auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
        std::unique_lock lock(mtx_);
        cv_.wait_until(lock, deadline, [this]() {
            return allWorkersIdle();
        });
        stats_.quiescent = allWorkersIdle();
        return stats_.quiescent;
    }

    void joinAll() {
        {
            std::lock_guard lock(mtx_);
            for (auto& w : workers_) {
                if (w.handle.joinable() && w.state != WorkerState::ShutdownComplete) {
                    w.state = WorkerState::ShutdownRequested;
                }
            }
        }
        for (auto& w : workers_) {
            if (w.handle.joinable()) {
                w.handle.join();
            }
            w.state = WorkerState::ShutdownComplete;
        }
        std::lock_guard lock(mtx_);
        stats_.activeThreads = 0;
    }

    Stats getStats() const {
        std::lock_guard lock(mtx_);
        return stats_;
    }

    bool isShutdownRequested() const {
        std::lock_guard lock(mtx_);
        return shutdownRequested_;
    }

    void clear() {
        std::lock_guard lock(mtx_);
        workers_.clear();
        stats_ = {};
        shutdownRequested_ = false;
        nextId_ = 1;
    }

private:
    void runWorker(uint32_t id) {
        for (auto& w : workers_) {
            if (w.id == id && w.hasTask && w.task) {
                w.task();
                w.state = WorkerState::Idle;
                std::lock_guard lock(mtx_);
                stats_.tasksCompleted++;
                if (stats_.activeThreads > 0) stats_.activeThreads--;
                cv_.notify_all();
                return;
            }
        }
        std::lock_guard lock(mtx_);
        stats_.tasksFailed++;
    }

    bool allWorkersIdle() const {
        for (auto& w : workers_) {
            if (w.state == WorkerState::Running) return false;
        }
        return true;
    }

    mutable std::mutex mtx_;
    std::condition_variable cv_;
    std::vector<WorkerThread> workers_;
    Stats stats_{};
    bool shutdownRequested_ = false;
    uint32_t nextId_ = 1;
};

inline VulkanThreadManager& GlobalThreadManager() {
    static VulkanThreadManager manager;
    return manager;
}

}
