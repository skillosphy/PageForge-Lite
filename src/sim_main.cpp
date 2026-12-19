#include "buffer_pool.h"
#include "sim_util.h"
#include "trace_reader.h"

#include <exception>
#include <iostream>
#include <memory>
#include <string>

int main(int argc, char* argv[]) {
    if (argc != 4) {
        std::cerr << "Usage: " << argv[0] << " <trace_file> <frames> <policy>\n";
        return 1;
    }

    const std::string trace_path = argv[1];
    const std::string frames_arg = argv[2];
    const std::string policy_name = argv[3];

    try {
        const std::size_t frames = pageforge::ParseFrames(frames_arg);
        auto policy = pageforge::CreatePolicy(policy_name, frames);
        const auto accesses = pageforge::ReadTraceFile(trace_path);

        pageforge::BufferPool pool(frames, std::move(policy));
        for (const auto& access : accesses) {
            pool.Access(access.page_id, access.is_write);
        }

        pageforge::PrintPoolLine(std::cout, policy_name, pool);
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << '\n';
        return 1;
    }

    return 0;
}
