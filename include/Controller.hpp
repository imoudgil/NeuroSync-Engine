#pragma once

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <optional>

struct Waypoint {
    double t;
    double p;
    double v;
    double a;
};

class TrajectoryBuffer {
public:
    void push(const Waypoint& wp) {
        {
            std::lock_guard<std::mutex> lock(mtx_);
            queue_.push_back(wp);
        }
        cv_.notify_one();
    }

    std::optional<Waypoint> waitAndPop(std::atomic<bool>& running) {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait(lock, [&]() {
            return !queue_.empty() || !running.load();
        });

        if (!running.load() && queue_.empty()) {
            return std::nullopt;
        }

        Waypoint wp = queue_.front();
        queue_.pop_front();
        return wp;
    }

    std::optional<Waypoint> tryPop() {
        std::lock_guard<std::mutex> lock(mtx_);
        if (queue_.empty()) {
            return std::nullopt;
        }

        Waypoint wp = queue_.front();
        queue_.pop_front();
        return wp;
    }

    void notifyShutdown() {
        cv_.notify_all();
    }

private:
    std::deque<Waypoint> queue_;
    mutable std::mutex mtx_;
    std::condition_variable cv_;
};