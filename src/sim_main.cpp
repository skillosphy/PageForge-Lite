#include "arc_policy.h"
#include "buffer_pool.h"
#include "clock_policy.h"
#include "lru2_policy.h"
#include "lru_policy.h"
#include "trace_reader.h"

#include <cstdlib>
#include <exception>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>

namespace {

std::unique_ptr<pageforge::Policy> CreatePolicy(const std::string& name, std::size_t frames) {
    if (name == "lru") {
        return std::make_unique<pageforge::LruPolicy>();
    }
    if (name == "clock") {
        return std::make_unique<pageforge::ClockPolicy>(frames);
    }
    if (name == "lru2") {
        return std::make_unique<pageforge::Lru2Policy>();
    }
    if (name == "arc") {
        return std::make_unique<pageforge::ArcPolicy>(frames);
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

} // namespace

int main(int argc, char* argv[]) {
    if (argc != 4) {
        std::cerr << "Usage: " << argv[0] << " <trace_file> <frames> <policy>\n";
        return 1;
    }

    const std::string trace_path = argv[1];
    const std::string frames_arg = argv[2];
    const std::string policy_name = argv[3];

    try {
        const std::size_t frames = ParseFrames(frames_arg);
        auto policy = CreatePolicy(policy_name, frames);
        const auto accesses = pageforge::ReadTraceFile(trace_path);

        pageforge::BufferPool pool(frames, std::move(policy));
        for (const auto& access : accesses) {
            pool.Access(access.page_id, access.is_write);
        }

        const auto& stats = pool.Stats();
        std::cout << policy_name << ','
                  << frames << ','
                  << stats.hits << ','
                  << stats.misses << ','
                  << stats.evictions << ','
                  << stats.writebacks << ','
                  << std::fixed << std::setprecision(4) << stats.HitRatio() << '\n';
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << '\n';
        return 1;
    }

    return 0;
}
