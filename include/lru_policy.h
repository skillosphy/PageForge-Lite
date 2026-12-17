#pragma once

#include "policy.h"

#include <list>
#include <unordered_map>

namespace pageforge {

/// Least Recently Used (LRU) page-replacement policy.
class LruPolicy : public Policy {
public:
    void RecordAccess(int page_id) override;
    int Evict() override;
    void Remove(int page_id) override;
    std::size_t Size() const override;

private:
    // Front is most recently used; back is least recently used.
    std::list<int> order_;
    std::unordered_map<int, std::list<int>::iterator> positions_;
};

} // namespace pageforge
