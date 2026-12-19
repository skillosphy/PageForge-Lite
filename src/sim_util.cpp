#include "sim_util.h"

#include "arc_policy.h"
#include "clock_policy.h"
#include "lru2_policy.h"
#include "lru_policy.h"

#include <exception>
#include <iomanip>
#include <stdexcept>

namespace pageforge {

std::unique_ptr<Policy> CreatePolicy(const std::string& name, std::size_t frames) {
    if (name == "lru") {
        return std::make_unique<LruPolicy>();
    }
    if (name == "clock") {
        return std::make_unique<ClockPolicy>(frames);
    }
    if (name == "lru2") {
        return std::make_unique<Lru2Policy>();
    }
    if (name == "arc") {
        return std::make_unique<ArcPolicy>(frames);
    }
    throw std::invalid_argument("Unknown policy: " + name);
}

std::size_t ParseFrames(const std::string& arg) {
    std::size_t idx = 0;
    long long value = 0;
    try {
        value = std::stoll(arg, &idx, 10);
    } catch (const std::exception&) {
        throw std::invalid_argument("Invalid frame count: " + arg);
    }
    if (idx != arg.size() || value <= 0) {
        throw std::invalid_argument("Frame count must be a positive integer: " + arg);
    }
    return static_cast<std::size_t>(value);
}

void PrintPoolLine(std::ostream& out, const std::string& policy_name, const BufferPool& pool) {
    const auto& stats = pool.Stats();
    const auto old_flags = out.flags();
    const auto old_precision = out.precision();
    out << policy_name << ','
        << pool.Frames() << ','
        << stats.hits << ','
        << stats.misses << ','
        << stats.evictions << ','
        << stats.writebacks << ','
        << std::fixed << std::setprecision(4) << stats.HitRatio() << '\n';
    out.flags(old_flags);
    out.precision(old_precision);
}

} // namespace pageforge
