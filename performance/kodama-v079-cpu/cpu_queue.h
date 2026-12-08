#pragma once
#include <algorithm>
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace kodama::cpu {
enum class Lane { required, optional };
enum class Submit { accepted, full, optional_disabled, closed };

// An advisory ceiling for optional, independent host jobs; never size guest
// CPU, renderer, audio or synchronization-critical pools from this function.
inline unsigned optional_worker_ceiling(unsigned available_cpus,
                                        unsigned reserved_cpus,
                                        unsigned configured_cap,
                                        bool pressure) noexcept {
    if (pressure || available_cpus <= reserved_cpus) return 0;
    return std::min(available_cpus - reserved_cpus, configured_cap);
}

// Bounded MPMC dispatch queue. Callers own workers and execute outside locks.
// Close drains accepted jobs, then wait_take returns nullopt. Join workers and
// stop producers before destruction. No implicit thread, timer or polling.
template<class T> class WorkQueue {
    static_assert(std::is_nothrow_move_constructible_v<T>,
                  "Use a nothrow-movable task handle");
    static_assert(std::is_nothrow_destructible_v<T>);
    class Ring {
        std::vector<std::optional<T>> slots_;
        std::size_t head_ = 0, tail_ = 0, count_ = 0;
    public:
        explicit Ring(std::size_t n) : slots_(n) {}
        std::size_t size() const noexcept { return count_; }
        void push(T& t) noexcept {
            slots_[tail_].emplace(std::move(t));
            if (++tail_ == slots_.size()) tail_ = 0;
            ++count_;
        }
        std::optional<T> pop() noexcept {
            std::optional<T> result(std::move(slots_[head_]));
            slots_[head_].reset();
            if (++head_ == slots_.size()) head_ = 0;
            --count_;
            return result;
        }
    };
    static std::size_t validate(std::size_t capacity, std::size_t reserve,
                                std::size_t burst) {
        if (!capacity || reserve > capacity || !burst || capacity > 65536)
            throw std::invalid_argument("invalid Kodama queue limits");
        return capacity;
    }
    const std::size_t capacity_, optional_limit_, burst_;
    Ring required_, optional_;
    mutable std::mutex mutex_;
    std::condition_variable ready_;
    bool closed_ = false, optional_enabled_ = true;
    std::size_t consecutive_ = 0, peak_ = 0;
    std::size_t size_unlocked() const noexcept {
        return required_.size() + optional_.size();
    }
    std::optional<T> pop_unlocked() noexcept {
        if (optional_.size() && (!required_.size() || consecutive_ >= burst_)) {
            consecutive_ = 0;
            return optional_.pop();
        }
        if (required_.size()) {
            if (consecutive_ < burst_) ++consecutive_;
            return required_.pop();
        }
        consecutive_ = 0;
        return std::nullopt;
    }
public:
    struct Snapshot { std::size_t required, optional, peak; bool closed, optional_enabled; };
    // Reserve capacity for mandatory work. Burst controls dequeue fairness,
    // not execution order or real-time deadlines. Two rings preallocate slots.
    explicit WorkQueue(std::size_t capacity, std::size_t reserve,
                       std::size_t required_burst = 8)
        : capacity_(validate(capacity, reserve, required_burst)),
          optional_limit_(capacity_ - reserve), burst_(required_burst),
          required_(capacity_), optional_(optional_limit_) {}
    WorkQueue(const WorkQueue&) = delete;
    WorkQueue& operator=(const WorkQueue&) = delete;

    // On rejection, task remains owned by caller. Never silently drop required
    // jobs; integrate backpressure with the existing dependency scheduler.
    Submit try_submit(Lane lane, T& task) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (closed_) return Submit::closed;
            if (lane == Lane::optional && !optional_enabled_) return Submit::optional_disabled;
            if (size_unlocked() == capacity_ ||
                (lane == Lane::optional && optional_.size() == optional_limit_))
                return Submit::full;
            (lane == Lane::required ? required_ : optional_).push(task);
            peak_ = std::max(peak_, size_unlocked());
        }
        ready_.notify_one();
        return Submit::accepted;
    }
    // Gate future optional admissions only; does not interrupt admitted tasks.
    void allow_optional(bool enabled) {
        std::lock_guard<std::mutex> lock(mutex_);
        optional_enabled_ = enabled;
    }
    std::optional<T> try_take() {
        std::lock_guard<std::mutex> lock(mutex_);
        return pop_unlocked();
    }
    std::optional<T> wait_take() {
        std::unique_lock<std::mutex> lock(mutex_);
        ready_.wait(lock, [this] { return closed_ || size_unlocked() != 0; });
        return pop_unlocked();
    }
    void close() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            closed_ = true;
        }
        ready_.notify_all();
    }
    Snapshot snapshot() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return {required_.size(), optional_.size(), peak_, closed_, optional_enabled_};
    }
};
} // namespace kodama::cpu
