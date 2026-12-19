#pragma once

#include <string>
#include <vector>

namespace pageforge {

enum class OpType { kInsert, kGet, kDelete, kScan };

/// One index operation: I <key>, G <key>, D <key> or S <lo> <hi>.
/// For kScan, `key` is lo and `hi` is hi; otherwise `hi` is unused.
struct IndexOp {
    OpType type;
    int key;
    int hi;
};

/// Reads an operations file, skipping blank lines and lines starting with '#'.
std::vector<IndexOp> ReadOpsFile(const std::string& path);

} // namespace pageforge
