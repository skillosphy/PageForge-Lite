#pragma once

#include "policy.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <tuple>
#include <unordered_map>

namespace pageforge {

/// LRU-K (K = 2) page-replacement policy.
class Lru2Policy : public Policy {
public:
    void RecordAccess(int page_id) override;
    int Evict() override;
    void Remove(int page_id) override;
    std::size_t Size() const override;

private:
    struct Entry {
        std::uint64_t second_recent = 0;
        std::uint64_t most_recent = 0;
        bool has_two = false;
    };

    // Ordered by (has_two, key_time, page_id), where key_time is most_recent
    // when has_two == false (1 access) and second_recent when has_two == true.
    using OrderKey = std::tuple<bool, std::uint64_t, int>;

    std::uint64_t tick_ = 0;
    std::unordered_map<int, Entry> entries_;
    std::set<OrderKey> order_;
};

} // namespace pageforge
