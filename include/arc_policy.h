#pragma once

#include "policy.h"

#include <cstddef>
#include <list>
#include <unordered_map>

namespace pageforge {

/// Adaptive Replacement Cache (ARC) policy (Megiddo & Modha).
class ArcPolicy : public Policy {
public:
    explicit ArcPolicy(std::size_t capacity);

    void PrepareAccess(int page_id) override;
    void RecordAccess(int page_id) override;
    int Evict() override;
    void Remove(int page_id) override;
    std::size_t Size() const override;

private:
    enum class ListKind { T1, T2, B1, B2 };

    struct Entry {
        ListKind kind;
        std::list<int>::iterator iter;
    };

    void PopLru(std::list<int>& list);

    std::size_t capacity_;
    double p_ = 0.0;

    // Front is MRU; back is LRU.
    std::list<int> t1_;
    std::list<int> t2_;
    std::list<int> b1_;
    std::list<int> b2_;
    std::unordered_map<int, Entry> loc_;

    bool has_pending_ = false;
    int pending_page_ = 0;
};

} // namespace pageforge
