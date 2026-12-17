#pragma once

#include "policy.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>

namespace pageforge {

struct SimulationStats {
    std::uint64_t hits = 0;
    std::uint64_t misses = 0;
    std::uint64_t evictions = 0;
    std::uint64_t writebacks = 0;

    double HitRatio() const;
};

/// Simulates a fixed-capacity buffer pool driven by a pluggable Policy.
class BufferPool {
public:
    BufferPool(std::size_t frames, std::unique_ptr<Policy> policy);

    /// Processes one page access (read or write) according to Section 3 rules.
    void Access(int page_id, bool is_write);

    std::size_t Frames() const { return frames_; }
    const SimulationStats& Stats() const { return stats_; }

private:
    std::size_t frames_;
    std::unique_ptr<Policy> policy_;
    // Maps resident page_id -> dirty flag.
    std::unordered_map<int, bool> resident_dirty_;
    SimulationStats stats_;
};

} // namespace pageforge
