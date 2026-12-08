#pragma once
#include <cstdint>
#include <optional>
#include <algorithm>

namespace kodama::thermal {
// Android PowerManager / NDK thermal status numeric values (0..6).
enum class Level : int { normal, light, moderate, severe, critical };
struct Settings {
    std::uint64_t recovery_ms = 30000;
    std::uint64_t max_sample_gap_ms = 15000;
    bool allow_resolution_adjustment = false;
};
struct Advice {
    Level level;
    bool telemetry_available;
    bool allow_optional_precompile;
    bool allow_optional_prefetch;
    unsigned render_scale_percent; // upper bound relative to user baseline
    bool request_pause;
    bool resume_permitted; // host must explicitly obtain user consent
};
class Policy {
public:
    explicit Policy(Settings s = {}) : settings_(s) {
        settings_.recovery_ms = std::max<std::uint64_t>(1, s.recovery_ms);
        settings_.max_sample_gap_ms = std::max<std::uint64_t>(1, s.max_sample_gap_ms);
    }
    // Called on one owner thread with fresh samples and monotonic milliseconds.
    // nullopt / invalid values signal unavailable data, never a cool device.
    Advice observe(std::uint64_t now, std::optional<int> status) {
        if (last_ && now < *last_) return advice(); // discard out-of-order data
        const bool gap = last_ && now - *last_ > settings_.max_sample_gap_ms;
        const bool duplicate_time = last_ && now == *last_;
        last_ = now;
        available_ = status && *status >= 0 && *status <= 6;
        if (gap || !available_) cooler_since_.reset();
        if (!available_) return advice();
        const auto target = static_cast<Level>(std::min(*status, 4));
        if (target >= Level::critical) paused_ = true;
        if (target > level_) {
            level_ = target;
            cooler_since_.reset();
        } else if (target == level_) {
            cooler_since_.reset();
        } else {
            if (!cooler_since_) cooler_since_ = now;
            if (!duplicate_time && now - *cooler_since_ >= settings_.recovery_ms) {
                // One step per completed cooling interval, never jump to normal.
                level_ = static_cast<Level>(static_cast<int>(level_) - 1);
                cooler_since_.reset();
            }
        }
        return advice();
    }
    // Invalidate status on lifecycle changes or disconnected telemetry.
    // Retain protection and pause latch; never infer cooling from elapsed sleep.
    void invalidate() { available_ = false; cooler_since_.reset(); }
    bool acknowledge_resume(std::uint64_t now) {
        if (!paused_ || !available_ || level_ > Level::light || !last_ ||
            now < *last_ || now - *last_ > settings_.max_sample_gap_ms) return false;
        paused_ = false;
        return true;
    }
    Advice advice() const {
        return {level_, available_, available_ && !paused_ && level_ == Level::normal,
                available_ && !paused_ && level_ <= Level::light,
                settings_.allow_resolution_adjustment && level_ >= Level::severe ? 75u :
                settings_.allow_resolution_adjustment && level_ >= Level::moderate ? 90u : 100u,
                paused_, paused_ && available_ && level_ <= Level::light};
    }
private:
    Settings settings_;
    Level level_ = Level::normal;
    bool available_ = false, paused_ = false;
    std::optional<std::uint64_t> last_, cooler_since_;
};
} // namespace kodama::thermal
