#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace kodama::driver {
// Policy only. The integration owns Vulkan loading, probing and device lifetime.
enum class Kind { system, custom };
enum class Failure { loader, initialization, device_lost, incorrect_rendering, out_of_memory, unrelated };
struct Candidate {
    std::string build_id; // exact implementation + version + package fingerprint
    Kind kind = Kind::system;
    uint32_t vendor = 0, device = 0;
    bool trusted = false, probe_passed = false;
    uint64_t capabilities = 0; // renderer-defined feature bitmask
    uint32_t api_version = 0; // normalized Vulkan core version (no variant)
};
struct Workload {
    std::string title, revision, renderer_build;
    uint32_t vendor = 0, device = 0, minimum_api = 0;
    uint64_t required = 0;
    bool allow_custom = false;
};
enum class Verdict { prefer, avoid };
struct Rule {
    std::string title, revision, renderer_build, driver_build;
    uint32_t vendor = 0, device = 0;
    Verdict verdict = Verdict::avoid;
};
struct Key {
    std::string title, revision, renderer_build, driver_build;
    uint32_t vendor, device;
    bool operator<(const Key& other) const {
        return std::tie(title, revision, renderer_build, driver_build, vendor, device) <
            std::tie(other.title, other.revision, other.renderer_build, other.driver_build, other.vendor, other.device);
    }
};
inline Key key(const Workload& w, const Candidate& c) {
    return {w.title, w.revision, w.renderer_build, c.build_id, w.vendor, w.device};
}
inline bool valid(const Workload& w) {
    return !w.title.empty() && !w.revision.empty() && !w.renderer_build.empty() && w.vendor && w.device && w.minimum_api;
}
inline bool matches(const Rule& r, const Workload& w, const Candidate& c) {
    return r.title == w.title && r.revision == w.revision && r.renderer_build == w.renderer_build &&
           r.driver_build == c.build_id && r.vendor == w.vendor && r.device == w.device;
}
class Session {
    Workload workload_;
    std::set<Key> blocked_;
    std::set<std::string> attempted_;
    std::optional<Candidate> active_;
    bool stopped_ = false;
public:
    explicit Session(Workload workload, std::set<Key> prior = {}) : workload_(std::move(workload)), blocked_(std::move(prior)) {}
    // Call from the owning thread, before device creation, or after full teardown.
    // Prefer exact validated profiles. Unknown custom drivers are never auto-selected.
    std::optional<Candidate> select(const std::vector<Candidate>& candidates, const std::vector<Rule>& rules) {
        if (stopped_ || active_ || !valid(workload_)) return std::nullopt;
        const Candidate* best = nullptr;
        int best_rank = -1;
        for (const auto& c : candidates) {
            if (c.build_id.empty() || !c.trusted || !c.probe_passed || c.vendor != workload_.vendor || c.device != workload_.device ||
                c.api_version < workload_.minimum_api || (c.capabilities & workload_.required) != workload_.required ||
                blocked_.count(key(workload_, c)) || attempted_.count(c.build_id)) continue;
            // Ambiguous IDs are unsafe even if only one duplicate would be eligible.
            if (std::count_if(candidates.begin(), candidates.end(), [&](const Candidate& x){return x.build_id == c.build_id;}) != 1) continue;
            bool preferred = false, avoided = false;
            for (const auto& r : rules) if (matches(r, workload_, c)) {
                preferred |= r.verdict == Verdict::prefer;
                avoided |= r.verdict == Verdict::avoid;
            }
            if (avoided || (c.kind == Kind::custom && (!workload_.allow_custom || !preferred))) continue;
            int rank = preferred ? 2 : 1;
            // At equal rank favor the system implementation; then stable ID ordering.
            if (!best || rank > best_rank || (rank == best_rank &&
                ((c.kind == Kind::system && best->kind != Kind::system) ||
                 (c.kind == best->kind && c.build_id < best->build_id)))) {
                best = &c; best_rank = rank;
            }
        }
        if (!best) return std::nullopt;
        attempted_.insert(best->build_id);
        active_ = *best;
        return active_;
    }
    // Explicit confirmation that the previous implementation is no longer active.
    // An OOM/unrelated failure is not evidence of driver incompatibility; stop instead.
    // For device loss or rendering errors, persistence is intentionally NOT automatic.
    bool report_failure_after_teardown(Failure failure, bool teardown_complete) {
        if (!active_ || !teardown_complete || stopped_) return false;
        if (failure == Failure::out_of_memory || failure == Failure::unrelated) {
            active_.reset(); stopped_ = true; return false;
        }
        blocked_.insert(key(workload_, *active_));
        active_.reset();
        return true;
    }
    void finish_after_teardown() { active_.reset(); stopped_ = true; }
    const std::set<Key>& session_quarantine() const { return blocked_; }
    bool active() const { return active_.has_value(); }
};
} // namespace kodama::driver
