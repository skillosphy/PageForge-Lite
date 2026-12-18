#include "buffer_pool.h"

#include <stdexcept>
#include <utility>

namespace pageforge {

double SimulationStats::HitRatio() const {
    const std::uint64_t total = hits + misses;
    if (total == 0) {
        return 0.0;
    }
    return static_cast<double>(hits) / static_cast<double>(total);
}

BufferPool::BufferPool(std::size_t frames, std::unique_ptr<Policy> policy)
    : frames_(frames), policy_(std::move(policy)) {
    if (frames_ == 0) {
        throw std::invalid_argument("Buffer pool frames must be greater than 0");
    }
    if (!policy_) {
        throw std::invalid_argument("Buffer pool policy must not be null");
    }
}

void BufferPool::Access(int page_id, bool is_write) {
    auto it = resident_dirty_.find(page_id);
    if (it != resident_dirty_.end()) {
        ++stats_.hits;
        if (is_write) {
            it->second = true;
        }
        policy_->RecordAccess(page_id);
        return;
    }

    ++stats_.misses;
    policy_->PrepareAccess(page_id);
    if (resident_dirty_.size() == frames_) {
        const int victim = policy_->Evict();
        policy_->Remove(victim);
        ++stats_.evictions;

        auto vit = resident_dirty_.find(victim);
        if (vit == resident_dirty_.end()) {
            throw std::logic_error("Policy evicted a non-resident page");
        }
        if (vit->second) {
            ++stats_.writebacks;
        }
        resident_dirty_.erase(vit);
    }

    resident_dirty_.emplace(page_id, is_write);
    policy_->RecordAccess(page_id);
}

} // namespace pageforge
