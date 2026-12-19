#include "extendible_hash.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace pageforge {

ExtendibleHash::ExtendibleHash(PageAccessFn on_access) : on_access_(std::move(on_access)) {
    // Start state (not counted as accesses): directory on page 0, global depth 1,
    // buckets on pages 1 and 2 with local depth 1. Next page ID is 3.
    buckets_.push_back(Bucket{1, 1, {}});
    buckets_.push_back(Bucket{2, 1, {}});
    directory_ = {0, 1};
}

void ExtendibleHash::Touch(int page_id, bool is_write) {
    ++accesses_;
    if (on_access_) {
        on_access_(page_id, is_write);
    }
}

std::size_t ExtendibleHash::SlotFor(int key) const {
    // hash(k) = k; the low global_depth bits pick the directory slot.
    const auto h = static_cast<std::uint32_t>(key);
    const std::uint32_t mask = (1u << global_depth_) - 1u;
    return static_cast<std::size_t>(h & mask);
}

void ExtendibleHash::Insert(int key) {
    while (true) {
        Touch(kDirectoryPage, false);
        const std::size_t bidx = directory_[SlotFor(key)];
        Bucket& bucket = buckets_[bidx];

        const bool exists = std::find(bucket.keys.begin(), bucket.keys.end(), key) != bucket.keys.end();
        if (exists) {
            Touch(bucket.page_id, true);
            return;
        }
        if (bucket.keys.size() < kBucketCapacity) {
            bucket.keys.push_back(key);
            Touch(bucket.page_id, true);
            return;
        }
        Split(bidx);
    }
}

void ExtendibleHash::Split(std::size_t bucket_idx) {
    if (buckets_[bucket_idx].local_depth >= 31) {
        throw std::overflow_error("Extendible hash depth limit reached");
    }

    // Double the directory first if local depth equals global depth.
    if (buckets_[bucket_idx].local_depth == global_depth_) {
        const std::size_t old_size = directory_.size();
        directory_.reserve(old_size * 2);
        for (std::size_t i = 0; i < old_size; ++i) {
            directory_.push_back(directory_[i]);
        }
        ++global_depth_;
        ++doublings_;
    }

    const int bit = buckets_[bucket_idx].local_depth;
    const std::uint32_t bit_mask = 1u << bit;

    Bucket fresh{next_page_id_++, bit + 1, {}};
    const std::size_t new_idx = buckets_.size();
    buckets_.push_back(std::move(fresh));

    // Re-fetch after push_back, which may have reallocated buckets_.
    Bucket& old_bucket = buckets_[bucket_idx];
    Bucket& new_bucket = buckets_[new_idx];

    // Move keys whose bit number `bit` is 1 into the new bucket (order kept).
    std::vector<int> stay;
    for (int k : old_bucket.keys) {
        if (static_cast<std::uint32_t>(k) & bit_mask) {
            new_bucket.keys.push_back(k);
        } else {
            stay.push_back(k);
        }
    }
    old_bucket.keys = std::move(stay);
    old_bucket.local_depth = bit + 1;

    // Redirect directory entries that pointed to the old bucket and have the bit set.
    for (std::size_t slot = 0; slot < directory_.size(); ++slot) {
        if (directory_[slot] == bucket_idx && (static_cast<std::uint32_t>(slot) & bit_mask)) {
            directory_[slot] = new_idx;
        }
    }

    ++splits_;
    Touch(old_bucket.page_id, true);
    Touch(new_bucket.page_id, true);
    Touch(kDirectoryPage, true);
}

bool ExtendibleHash::Get(int key) {
    Touch(kDirectoryPage, false);
    const Bucket& bucket = buckets_[directory_[SlotFor(key)]];
    Touch(bucket.page_id, false);
    const bool found = std::find(bucket.keys.begin(), bucket.keys.end(), key) != bucket.keys.end();
    if (found) {
        ++gets_found_;
    }
    return found;
}

bool ExtendibleHash::Delete(int key) {
    Touch(kDirectoryPage, false);
    Bucket& bucket = buckets_[directory_[SlotFor(key)]];
    auto it = std::find(bucket.keys.begin(), bucket.keys.end(), key);
    if (it == bucket.keys.end()) {
        Touch(bucket.page_id, false);
        return false;
    }
    bucket.keys.erase(it);
    Touch(bucket.page_id, true);
    return true;
}

std::vector<int> ExtendibleHash::DirectoryPages() const {
    std::vector<int> pages;
    pages.reserve(directory_.size());
    for (std::size_t idx : directory_) {
        pages.push_back(buckets_[idx].page_id);
    }
    return pages;
}

std::size_t ExtendibleHash::BucketIndexByPage(int page_id) const {
    for (std::size_t i = 0; i < buckets_.size(); ++i) {
        if (buckets_[i].page_id == page_id) {
            return i;
        }
    }
    throw std::out_of_range("No bucket on page " + std::to_string(page_id));
}

int ExtendibleHash::LocalDepth(int page_id) const {
    return buckets_[BucketIndexByPage(page_id)].local_depth;
}

const std::vector<int>& ExtendibleHash::BucketKeys(int page_id) const {
    return buckets_[BucketIndexByPage(page_id)].keys;
}

} // namespace pageforge
