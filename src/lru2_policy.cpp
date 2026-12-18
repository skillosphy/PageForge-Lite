#include "lru2_policy.h"

#include <stdexcept>

namespace pageforge {

void Lru2Policy::RecordAccess(int page_id) {
    const std::uint64_t now = tick_++;
    auto it = entries_.find(page_id);
    if (it == entries_.end()) {
        entries_.emplace(page_id, Entry{0, now, false});
        order_.emplace(false, now, page_id);
        return;
    }

    Entry& entry = it->second;
    const std::uint64_t old_key_time = entry.has_two ? entry.second_recent : entry.most_recent;
    order_.erase(OrderKey{entry.has_two, old_key_time, page_id});

    entry.second_recent = entry.most_recent;
    entry.most_recent = now;
    entry.has_two = true;

    order_.emplace(true, entry.second_recent, page_id);
}

int Lru2Policy::Evict() {
    if (order_.empty()) {
        throw std::logic_error("Cannot evict from an empty Lru2Policy");
    }
    return std::get<2>(*order_.begin());
}

void Lru2Policy::Remove(int page_id) {
    auto it = entries_.find(page_id);
    if (it == entries_.end()) {
        return;
    }
    const Entry& entry = it->second;
    const std::uint64_t key_time = entry.has_two ? entry.second_recent : entry.most_recent;
    order_.erase(OrderKey{entry.has_two, key_time, page_id});
    entries_.erase(it);
}

std::size_t Lru2Policy::Size() const {
    return entries_.size();
}

} // namespace pageforge
