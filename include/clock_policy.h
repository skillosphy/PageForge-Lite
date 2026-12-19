#pragma once

#include "policy.h"

#include <cstddef>
#include <unordered_map>
#include <vector>

namespace pageforge {

/// Clock (second-chance) page-replacement policy.
class ClockPolicy : public Policy {
public:
    explicit ClockPolicy(std::size_t capacity);

    void RecordAccess(int page_id) override;
    int Evict() override;
    void Remove(int page_id) override;
    std::size_t Size() const override;

private:
    struct Frame {
        int page_id = 0;
        bool occupied = false;
        bool ref_bit = false;
    };

    std::vector<Frame> frames_;
    std::unordered_map<int, std::size_t> page_to_frame_;
    std::size_t hand_ = 0;
};

} // namespace pageforge
