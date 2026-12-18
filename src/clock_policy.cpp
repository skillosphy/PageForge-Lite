#include "clock_policy.h"

#include <stdexcept>

namespace pageforge {

ClockPolicy::ClockPolicy(std::size_t capacity) : frames_(capacity) {
    if (capacity == 0) {
        throw std::invalid_argument("ClockPolicy capacity must be greater than 0");
    }
}

void ClockPolicy::RecordAccess(int page_id) {
    auto it = page_to_frame_.find(page_id);
    if (it != page_to_frame_.end()) {
        frames_[it->second].ref_bit = true;
        return;
    }

    if (page_to_frame_.size() >= frames_.size()) {
        throw std::logic_error("ClockPolicy is full; Evict() and Remove() must be called first");
    }

    // Place the newly loaded page at hand_ if free (matches initial 0..N-1 fill
    // and post-eviction placement), or scan forward for a free slot if needed.
    std::size_t target = hand_;
    if (frames_[target].occupied) {
        for (std::size_t i = 0; i < frames_.size(); ++i) {
            const std::size_t idx = (hand_ + i) % frames_.size();
            if (!frames_[idx].occupied) {
                target = idx;
                break;
            }
        }
    }

    frames_[target].page_id = page_id;
    frames_[target].occupied = true;
    frames_[target].ref_bit = true;
    page_to_frame_.emplace(page_id, target);
    hand_ = (target + 1) % frames_.size();
}

int ClockPolicy::Evict() {
    if (page_to_frame_.empty()) {
        throw std::logic_error("Cannot evict from an empty ClockPolicy");
    }

    while (true) {
        Frame& frame = frames_[hand_];
        if (!frame.occupied) {
            hand_ = (hand_ + 1) % frames_.size();
            continue;
        }
        if (frame.ref_bit) {
            frame.ref_bit = false;
            hand_ = (hand_ + 1) % frames_.size();
            continue;
        }
        // Leave hand_ pointing at the victim frame so the next load takes it.
        return frame.page_id;
    }
}

void ClockPolicy::Remove(int page_id) {
    auto it = page_to_frame_.find(page_id);
    if (it == page_to_frame_.end()) {
        return;
    }
    const std::size_t idx = it->second;
    frames_[idx].occupied = false;
    frames_[idx].ref_bit = false;
    frames_[idx].page_id = 0;
    page_to_frame_.erase(it);
}

std::size_t ClockPolicy::Size() const {
    return page_to_frame_.size();
}

} // namespace pageforge
