#include "arc_policy.h"

#include <algorithm>
#include <stdexcept>

namespace pageforge {

ArcPolicy::ArcPolicy(std::size_t capacity) : capacity_(capacity) {
    if (capacity_ == 0) {
        throw std::invalid_argument("ArcPolicy capacity must be greater than 0");
    }
}

void ArcPolicy::PrepareAccess(int page_id) {
    pending_page_ = page_id;
    has_pending_ = true;

    auto it = loc_.find(page_id);
    if (it == loc_.end()) {
        return;
    }

    if (it->second.kind == ListKind::B1) {
        const double delta = (b1_.size() >= b2_.size())
                                 ? 1.0
                                 : static_cast<double>(b2_.size()) / static_cast<double>(b1_.size());
        p_ = std::min(static_cast<double>(capacity_), p_ + delta);
    } else if (it->second.kind == ListKind::B2) {
        const double delta = (b2_.size() >= b1_.size())
                                 ? 1.0
                                 : static_cast<double>(b1_.size()) / static_cast<double>(b2_.size());
        p_ = std::max(0.0, p_ - delta);
    }
}

int ArcPolicy::Evict() {
    if (t1_.empty() && t2_.empty()) {
        throw std::logic_error("Cannot evict from an empty ArcPolicy");
    }

    bool in_b2 = false;
    if (has_pending_) {
        auto it = loc_.find(pending_page_);
        in_b2 = (it != loc_.end() && it->second.kind == ListKind::B2);
    }

    const double t1_sz = static_cast<double>(t1_.size());
    if (!t1_.empty() && (t2_.empty() || (in_b2 && t1_sz == p_) || (t1_sz > p_))) {
        return t1_.back();
    }
    return t2_.back();
}

void ArcPolicy::Remove(int page_id) {
    auto it = loc_.find(page_id);
    if (it == loc_.end()) {
        return;
    }

    if (it->second.kind == ListKind::T1) {
        bool drop_without_ghost = false;
        if (has_pending_) {
            auto pit = loc_.find(pending_page_);
            const bool pending_in_ghost =
                (pit != loc_.end() && (pit->second.kind == ListKind::B1 || pit->second.kind == ListKind::B2));
            if (!pending_in_ghost && t1_.size() == capacity_ && b1_.empty()) {
                drop_without_ghost = true;
            }
        }

        t1_.erase(it->second.iter);
        if (drop_without_ghost) {
            loc_.erase(it);
        } else {
            b1_.push_front(page_id);
            it->second = Entry{ListKind::B1, b1_.begin()};
        }
    } else if (it->second.kind == ListKind::T2) {
        t2_.erase(it->second.iter);
        b2_.push_front(page_id);
        it->second = Entry{ListKind::B2, b2_.begin()};
    }
}

void ArcPolicy::RecordAccess(int page_id) {
    has_pending_ = false;

    auto it = loc_.find(page_id);
    if (it != loc_.end()) {
        switch (it->second.kind) {
            case ListKind::T1:
                t1_.erase(it->second.iter);
                t2_.push_front(page_id);
                it->second = Entry{ListKind::T2, t2_.begin()};
                return;
            case ListKind::T2:
                t2_.splice(t2_.begin(), t2_, it->second.iter);
                return;
            case ListKind::B1:
                b1_.erase(it->second.iter);
                t2_.push_front(page_id);
                it->second = Entry{ListKind::T2, t2_.begin()};
                return;
            case ListKind::B2:
                b2_.erase(it->second.iter);
                t2_.push_front(page_id);
                it->second = Entry{ListKind::T2, t2_.begin()};
                return;
        }
    }

    // Case IV: page_id is not in T1, T2, B1, or B2.
    if (t1_.size() + b1_.size() == capacity_) {
        if (!b1_.empty()) {
            PopLru(b1_);
        }
    } else if (t1_.size() + b1_.size() < capacity_) {
        const std::size_t total = t1_.size() + t2_.size() + b1_.size() + b2_.size();
        if (total >= 2 * capacity_ && !b2_.empty()) {
            PopLru(b2_);
        }
    }

    t1_.push_front(page_id);
    loc_.emplace(page_id, Entry{ListKind::T1, t1_.begin()});
}

std::size_t ArcPolicy::Size() const {
    return t1_.size() + t2_.size();
}

void ArcPolicy::PopLru(std::list<int>& list) {
    if (list.empty()) {
        return;
    }
    const int lru_page = list.back();
    list.pop_back();
    loc_.erase(lru_page);
}

} // namespace pageforge
