#include "ops_reader.h"

#include <cctype>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace pageforge {

std::vector<IndexOp> ReadOpsFile(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        throw std::runtime_error("Failed to open ops file: " + path);
    }

    std::vector<IndexOp> ops;
    std::string line;
    std::size_t line_num = 0;
    while (std::getline(in, line)) {
        ++line_num;

        std::size_t first = 0;
        while (first < line.size() && std::isspace(static_cast<unsigned char>(line[first]))) {
            ++first;
        }
        if (first == line.size() || line[first] == '#') {
            continue;
        }

        std::istringstream iss(line);
        std::string code;
        std::string extra;
        IndexOp op{OpType::kGet, 0, 0};
        bool ok = static_cast<bool>(iss >> code >> op.key);
        if (ok) {
            if (code == "I") {
                op.type = OpType::kInsert;
            } else if (code == "G") {
                op.type = OpType::kGet;
            } else if (code == "D") {
                op.type = OpType::kDelete;
            } else if (code == "S") {
                op.type = OpType::kScan;
                ok = static_cast<bool>(iss >> op.hi);
            } else {
                ok = false;
            }
        }
        if (!ok || (iss >> extra)) {
            throw std::runtime_error("Invalid ops line " + std::to_string(line_num) + ": " + line);
        }
        ops.push_back(op);
    }

    return ops;
}

} // namespace pageforge
