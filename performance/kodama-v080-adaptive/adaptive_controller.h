#pragma once
#include "thermal_policy.h"
#include "memory_budget.h"
#include "cpu_queue.h"
#include <optional>
#include <stdexcept>
#include <algorithm>
#include <cstdint>

namespace kodama::adaptive {
// One owner thread, one renderer heap. All times from the same monotonic clock.
struct Config {
    thermal::Settings thermal_settings{};
    memory::Config memory_settings{};
    std::uint64_t memory_max_age_ms = 5000;
    unsigned reserved_cpus = 4, optional_worker_cap = 2;
};
struct Decision {
    bool telemetry_fresh = false;
    bool pause_requested = false, resume_permitted = false;
    bool optional_precompile = false, optional_prefetch = false;
    bool optional_cache_growth = false;
    unsigned optional_workers = 0, render_scale_percent = 100;
    memory::Bytes reclaim_bytes = 0, cache_target = 0;
};
class Controller {
    Config config_;
    thermal::Policy thermal_;
    memory::Controller memory_;
    std::optional<std::uint64_t> clock_, thermal_time_, memory_time_;
    std::optional<memory::Sample> sample_;
    std::optional<memory::Decision> memory_decision_;
    memory::Pressure last_pressure_ = memory::Pressure::Normal;
    bool active_ = false;
    unsigned cpus_ = 0;
    bool advance(std::uint64_t now) {
        if (clock_ && now < *clock_) return false;
        clock_ = now;
        if (!thermal_time_ || now - *thermal_time_ > config_.thermal_settings.max_sample_gap_ms)
            thermal_.invalidate();
        return true;
    }
    void break_memory_recovery() {
        // Feed a pressure-only marker to reset a partial recovery streak without
        // pretending stale measurements are fresh or exposing a reclaim request.
        if (last_pressure_ != memory::Pressure::Normal) {
            memory::Sample marker; marker.os_pressure = last_pressure_;
            memory_.update(marker);
        }
    }
    bool memory_fresh() const {
        return active_ && clock_ && memory_time_ && sample_ && memory_decision_ &&
            *clock_ - *memory_time_ <= config_.memory_max_age_ms;
    }
public:
    explicit Controller(Config c = {}) : config_(c), thermal_(c.thermal_settings), memory_(c.memory_settings) {
        if (!c.memory_max_age_ms || !c.thermal_settings.max_sample_gap_ms ||
            !c.thermal_settings.recovery_ms) throw std::invalid_argument("invalid sample age or recovery interval");
    }
    // New run or host lifecycle change. Preserve pressure and thermal pause latch.
    void set_active(std::uint64_t now, bool active) {
        if (!advance(now) || active_ == active) return;
        break_memory_recovery();
        active_ = active;
        thermal_.invalidate(); thermal_time_.reset(); memory_time_.reset();
        sample_.reset(); memory_decision_.reset();
    }
    void set_available_cpus(std::uint64_t now, unsigned cpus) {
        if (advance(now)) cpus_ = cpus;
    }
    // Each callback supplies acquisition time, not a repeated cached reading.
    void observe_thermal(std::uint64_t now, std::optional<int> status) {
        if (!advance(now) || !active_ || (thermal_time_ && now <= *thermal_time_)) return;
        thermal_time_ = now; thermal_.observe(now, status);
    }
    void observe_memory(std::uint64_t now, const memory::Sample& sample) {
        if (!advance(now) || !active_ || (memory_time_ && now <= *memory_time_)) return;
        if (memory_time_ && now - *memory_time_ > config_.memory_max_age_ms) break_memory_recovery();
        memory_time_ = now; sample_ = sample; memory_decision_ = memory_.update(sample);
        last_pressure_ = memory_decision_->pressure;
    }
    Decision tick(std::uint64_t now) {
        advance(now); return decision();
    }
    Decision decision() const {
        const auto t = thermal_.advice();
        const bool mf = memory_fresh();
        const bool fresh = active_ && t.telemetry_available && mf;
        const bool calm = fresh && memory_decision_->pressure == memory::Pressure::Normal;
        Decision d;
        d.telemetry_fresh = fresh;
        d.pause_requested = t.request_pause;
        d.resume_permitted = active_ && t.resume_permitted;
        d.render_scale_percent = t.render_scale_percent;
        const bool can_work = calm && !d.pause_requested;
        d.optional_precompile = can_work && t.allow_optional_precompile;
        d.optional_prefetch = can_work && t.allow_optional_prefetch;
        d.optional_cache_growth = d.optional_prefetch && memory_decision_->allow_optional_growth;
        d.optional_workers = cpu::optional_worker_ceiling(cpus_, config_.reserved_cpus,
            config_.optional_worker_cap, !(d.optional_precompile || d.optional_prefetch));
        if (!d.optional_workers) d.optional_precompile = d.optional_prefetch = d.optional_cache_growth = false;
        if (mf) {
            d.reclaim_bytes = memory_decision_->safe_reclaim;
            d.cache_target = memory_decision_->cache_target;
        }
        return d;
    }
    // Explicit user consent only; host still owns actual pause/resume lifecycle.
    bool acknowledge_resume(std::uint64_t now) {
        return advance(now) && active_ && thermal_.acknowledge_resume(now);
    }
    // Use on renderer owner thread with projected allocation totals (including pending work).
    // Fresh snapshot must agree with the latest policy state; no mandatory work goes here.
    bool admit_optional_cache(std::uint64_t now, const memory::Sample& projected, memory::Bytes additional) {
        if (!advance(now) || !decision().optional_cache_growth) return false;
        return memory_.admit_optional(projected, *memory_decision_, additional);
    }
    // Use on a queue for speculative work only; accepted jobs still drain.
    template<class T> void apply_optional_gate(cpu::WorkQueue<T>& queue, bool precompile_queue) const {
        const auto d = decision();
        queue.allow_optional(precompile_queue ? d.optional_precompile : d.optional_prefetch);
    }
};
} // namespace kodama::adaptive
