#include "lru_policy.h"

#include <stdexcept>

namespace pageforge {

void LruPolicy::RecordAccess(int page_id) {
    auto it = positions_.find(page_id);
    if (it != positions_.end()) {
        order_.splice(order_.begin(), order_, it->second);
        return;
    }
    order_.push_front(page_id);
    positions_.emplace(page_id, order_.begin());
}

int LruPolicy::Evict() {
    if (order_.empty()) {
        throw std::logic_error("Cannot evict from an empty LRU policy");
    }
    return order_.back();
}

void LruPolicy::Remove(int page_id) {
    auto it = positions_.find(page_id);
    if (it == positions_.end()) {
        return;
    }
    order_.erase(it->second);
    positions_.erase(it);
}

std::size_t LruPolicy::Size() const {
    return order_.size();
}

} // namespace pageforge
