#pragma once

#include <string>
#include <vector>

namespace pageforge {

/// A single buffer-pool trace access parsed from <page_id> <R|W>.
struct TraceAccess {
    int page_id;
    bool is_write;
};

/// Reads a trace file, skipping blank lines and lines starting with '#'.
std::vector<TraceAccess> ReadTraceFile(const std::string& path);

} // namespace pageforge
