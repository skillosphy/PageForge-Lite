#include "trace_reader.h"

#include <cctype>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace pageforge {

std::vector<TraceAccess> ReadTraceFile(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        throw std::runtime_error("Failed to open trace file: " + path);
    }

    std::vector<TraceAccess> accesses;
    std::string line;
    std::size_t line_num = 0;
    while (std::getline(in, line)) {
        ++line_num;

        // Skip leading whitespace to detect blank lines and '#' comments cleanly.
        std::size_t first = 0;
        while (first < line.size() && std::isspace(static_cast<unsigned char>(line[first]))) {
            ++first;
        }
        if (first == line.size() || line[first] == '#') {
            continue;
        }

        std::istringstream iss(line);
        int page_id = 0;
        std::string op;
        std::string extra;
        if (!(iss >> page_id >> op) || (iss >> extra) || (op != "R" && op != "W")) {
            throw std::runtime_error("Invalid trace line " + std::to_string(line_num) + ": " + line);
        }

        accesses.push_back(TraceAccess{page_id, op == "W"});
    }

    return accesses;
}

} // namespace pageforge
