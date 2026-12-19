#pragma once

#include "buffer_pool.h"
#include "policy.h"

#include <cstddef>
#include <memory>
#include <ostream>
#include <string>

namespace pageforge {

/// Builds a policy by name: lru | clock | lru2 | arc. Throws on an unknown name.
std::unique_ptr<Policy> CreatePolicy(const std::string& name, std::size_t frames);

/// Parses a strictly positive integer frame count. Throws on bad input.
std::size_t ParseFrames(const std::string& arg);

/// Prints <policy>,<frames>,<hits>,<misses>,<evictions>,<writebacks>,<hit_ratio>.
void PrintPoolLine(std::ostream& out, const std::string& policy_name, const BufferPool& pool);

} // namespace pageforge
