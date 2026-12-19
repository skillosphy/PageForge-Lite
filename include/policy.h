#pragma once

#include <cstddef>

namespace pageforge {

/// Abstract replacement-policy interface (Section 2, Table 1).
class Policy {
public:
    virtual ~Policy() = default;

    /// Optional hook called on a miss before Evict(), so adaptive policies
    /// (such as ARC) can inspect the incoming page ID before choosing a victim.
    virtual void PrepareAccess(int /*page_id*/) {}

    /// Called on every access to a resident page, and when a page is loaded.
    virtual void RecordAccess(int page_id) = 0;

    /// Returns the victim page to remove when the pool is full.
    virtual int Evict() = 0;

    /// Forgets a page that was evicted.
    virtual void Remove(int page_id) = 0;

    /// Number of pages the policy tracks as resident.
    virtual std::size_t Size() const = 0;
};

} // namespace pageforge
