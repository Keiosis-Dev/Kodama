#pragma once
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <stdexcept>

namespace kodama::performance {
// Optional host presentation limiter. Never use as the guest CPU/GPU clock.
// One presentation thread; control thread may interrupt or reconfigure.
class FramePacer {
public:
    using Clock = std::chrono::steady_clock;
    using Duration = std::chrono::nanoseconds;
    using Time = std::chrono::time_point<Clock, Duration>;
    struct Decision { bool wait; Time deadline; };

    // Pure scheduling state, also used by deterministic tests.
    class Schedule {
    public:
        void configure(unsigned hz, bool external_sync) {
            // Zero explicitly disables the host limiter.
            if (hz > 240) throw std::invalid_argument("host cap exceeds 240 Hz");
            period_ = hz && !external_sync ? Duration(1000000000LL / hz) : Duration::zero();
            armed_ = false;
        }
        void reset() { armed_ = false; }
        Decision next(Time now) {
            if (period_ == Duration::zero()) return {false, now};
            if (!armed_) {
                armed_ = true;
                deadline_ = now + period_;
                return {false, now};
            }
            const auto target = deadline_;
            if (now >= target) {
                // Don't issue a burst of catch-up presentations after a stall.
                const auto elapsed_periods = (now - target) / period_;
                deadline_ = target + period_ * (elapsed_periods + 1);
                return {false, now};
            }
            deadline_ = target + period_;
            return {true, target};
        }
    private:
        bool armed_ = false;
        Duration period_{};
        Time deadline_{};
    };

    // Call when the existing renderer already owns vsync/pacing; no double waits.
    void configure(unsigned hz, bool external_sync) {
        { std::lock_guard<std::mutex> lock(mutex_);
          schedule_.configure(hz, external_sync); ++generation_; }
        cv_.notify_all();
    }
    // Interrupt a current wait on pause, suspend, swapchain change, or stop.
    void suspend() {
        { std::lock_guard<std::mutex> lock(mutex_);
          suspended_ = true; schedule_.reset(); ++generation_; }
        cv_.notify_all();
    }
    void resume() {
        { std::lock_guard<std::mutex> lock(mutex_);
          suspended_ = false; schedule_.reset(); ++generation_; }
        cv_.notify_all();
    }
    // True means caller may present. False means caller must recheck its own
    // lifecycle/configuration before presenting. Never silently drop a guest frame.
    bool wait_before_present() {
        std::unique_lock<std::mutex> lock(mutex_);
        if (suspended_) return false;
        const auto generation = generation_;
        const auto decision = schedule_.next(std::chrono::time_point_cast<Duration>(Clock::now()));
        if (!decision.wait) return true;
        const bool interrupted = cv_.wait_until(lock, decision.deadline, [&] {
            return suspended_ || generation_ != generation;
        });
        return !interrupted;
    }
private:
    std::mutex mutex_;
    std::condition_variable cv_;
    Schedule schedule_;
    bool suspended_ = false;
    std::uint64_t generation_ = 0;
};
} // namespace kodama::performance
