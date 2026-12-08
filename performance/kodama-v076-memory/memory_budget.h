#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace kodama::memory {
using Bytes = std::uint64_t;
constexpr Bytes MiB = 1024ULL * 1024ULL;
constexpr Bytes sat_sub(Bytes a, Bytes b) noexcept { return a > b ? a-b : 0; }
constexpr Bytes sat_add(Bytes a, Bytes b) noexcept {
    return b > std::numeric_limits<Bytes>::max()-a ? std::numeric_limits<Bytes>::max() : a+b;
}
// Overflow-safe percentage of an unsigned byte count. p must be <=100.
constexpr Bytes pct(Bytes n, unsigned p) noexcept { return (n/100)*p + (n%100)*p/100; }
enum class Pressure { Normal, Elevated, Critical };
struct Sample {
    bool budget_valid = false;  // false when no usable driver estimate exists
    Bytes heap_budget = 0;
    Bytes heap_usage = 0;       // includes the tracked cache, if measured by driver
    Bytes cache_bytes = 0;      // committed, exclusively owned, reclaimable cache backing + pinned backing
    Bytes reclaimable_bytes = 0; // actually safe to free now
    Pressure os_pressure = Pressure::Normal;
};
struct Config {
    Bytes cache_cap = 512*MiB;
    Bytes fallback_cap = 128*MiB;
    unsigned elevated_percent = 80;
    unsigned critical_percent = 92;
    unsigned recovery_percent = 70;
    unsigned recovery_samples = 4;
};
struct Decision {
    Pressure pressure;
    Bytes cache_target;
    Bytes requested_reclaim;
    Bytes safe_reclaim;
    bool allow_optional_growth;
};
// One controller per physical heap. Call on the owning renderer thread only.
class Controller {
    Config c_;
    Pressure level_ = Pressure::Normal;
    unsigned calm_ = 0;
public:
    explicit Controller(Config c = {}) : c_(c) {
        if (!c_.recovery_samples || !c_.recovery_percent ||
            c_.recovery_percent >= c_.elevated_percent ||
            c_.elevated_percent >= c_.critical_percent || c_.critical_percent > 100 ||
            c_.fallback_cap > c_.cache_cap)
            throw std::invalid_argument("invalid memory policy");
    }
    Decision update(const Sample& s) noexcept {
        const bool known = s.budget_valid && s.heap_budget != 0;
        Pressure observed = s.os_pressure;
        if (known) {
            if (s.heap_usage >= pct(s.heap_budget,c_.critical_percent)) observed = Pressure::Critical;
            else if (s.heap_usage >= pct(s.heap_budget,c_.elevated_percent))
                observed = std::max(observed,Pressure::Elevated);
        }
        if (observed > level_) { level_ = observed; calm_ = 0; }
        else if (observed == Pressure::Normal && (!known || s.heap_usage < pct(s.heap_budget,c_.recovery_percent))) {
            if (level_ != Pressure::Normal && ++calm_ >= c_.recovery_samples) {
                level_ = Pressure::Normal; calm_ = 0;
            }
        } else calm_ = 0;
        // Only cap optional cache backing, never guest-required allocations.
        Bytes target = known ? std::min(c_.cache_cap,pct(s.heap_budget,25)) : c_.fallback_cap;
        if (level_ == Pressure::Elevated) target /= 2;
        if (level_ == Pressure::Critical) target = 0;
        // Heap pressure and cache overage overlap: use max, not sum.
        const Bytes heap_over = known ? sat_sub(s.heap_usage,pct(s.heap_budget,c_.elevated_percent)) : 0;
        const Bytes wanted = std::max(sat_sub(s.cache_bytes,target),heap_over);
        return {level_,target,wanted,std::min({wanted,s.cache_bytes,s.reclaimable_bytes}),
                level_ == Pressure::Normal && s.cache_bytes < target};
    }
    // projected_* must include all pending allocations; use a fresh snapshot.
    // Never use this as a gate for mandatory guest resources.
    bool admit_optional(const Sample& s, const Decision& d, Bytes additional) const noexcept {
        if (level_ != Pressure::Normal || !d.allow_optional_growth || !additional ||
            additional > sat_sub(d.cache_target,s.cache_bytes)) return false;
        if (s.os_pressure != Pressure::Normal) return false;
        if (!s.budget_valid || !s.heap_budget)
            return additional <= sat_sub(c_.fallback_cap,s.cache_bytes);
        return additional <= sat_sub(pct(s.heap_budget,c_.elevated_percent),s.heap_usage);
    }
};
struct CacheEntry {
    std::uint64_t id;
    Bytes bytes; // uniquely owned backing that will actually be freed
    std::uint64_t last_access; // monotonic recency, lower = older
    std::uint64_t last_submission; // same completion domain as completed_submission
    bool pinned;
};
struct EvictionPlan { std::vector<std::uint64_t> ids; Bytes bytes = 0; };
// Caller supplies unique IDs and disjoint backing, on the owning thread.
// Caller must revalidate pins/completion before destroying backing. For multiple
// queues, mark entries pinned until all queue dependencies have completed.
inline EvictionPlan choose_evictions(const std::vector<CacheEntry>& entries,
                                     std::uint64_t completed_submission, Bytes goal) {
    EvictionPlan plan;
    if (!goal) return plan;
    std::vector<const CacheEntry*> eligible;
    eligible.reserve(entries.size());
    for (const auto& e : entries)
        if (!e.pinned && e.bytes && e.last_submission <= completed_submission) eligible.push_back(&e);
    std::sort(eligible.begin(),eligible.end(),[](auto a, auto b){
        return a->last_access != b->last_access ? a->last_access < b->last_access : a->id < b->id;
    });
    for (auto e : eligible) {
        plan.ids.push_back(e->id);
        plan.bytes = sat_add(plan.bytes,e->bytes);
        if (plan.bytes >= goal) break;
    }
    return plan;
}
} // namespace kodama::memory
