#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace pageforge {

/// Callback invoked for every page touch: (page_id, is_write).
using PageAccessFn = std::function<void(int, bool)>;

/// Extendible hash index whose directory and buckets each live on one page
/// (Section 3, Table 3). Keys are kept in memory; every page touch is reported
/// through the access callback so a BufferPool can decide residency.
class ExtendibleHash {
public:
    static constexpr std::size_t kBucketCapacity = 4;
    static constexpr int kDirectoryPage = 0;

    explicit ExtendibleHash(PageAccessFn on_access);

    void Insert(int key);
    /// Returns true if the key is present.
    bool Get(int key);
    /// Returns true if the key was found and removed.
    bool Delete(int key);

    int GlobalDepth() const { return global_depth_; }
    std::size_t NumBuckets() const { return buckets_.size(); }
    std::uint64_t Splits() const { return splits_; }
    std::uint64_t Doublings() const { return doublings_; }
    std::uint64_t GetsFound() const { return gets_found_; }
    std::uint64_t Accesses() const { return accesses_; }

    /// Directory slot -> bucket page ID (for tests and inspection).
    std::vector<int> DirectoryPages() const;
    /// Local depth of the bucket stored on `page_id`.
    int LocalDepth(int page_id) const;
    /// Keys stored in the bucket on `page_id`, in insertion order.
    const std::vector<int>& BucketKeys(int page_id) const;

private:
    struct Bucket {
        int page_id;
        int local_depth;
        std::vector<int> keys;
    };

    void Touch(int page_id, bool is_write);
    std::size_t SlotFor(int key) const;
    std::size_t BucketIndexByPage(int page_id) const;
    void Split(std::size_t bucket_idx);

    PageAccessFn on_access_;
    int global_depth_ = 1;
    int next_page_id_ = 3;
    // directory_[slot] is an index into buckets_.
    std::vector<std::size_t> directory_;
    std::vector<Bucket> buckets_;

    std::uint64_t splits_ = 0;
    std::uint64_t doublings_ = 0;
    std::uint64_t gets_found_ = 0;
    std::uint64_t accesses_ = 0;
};

} // namespace pageforge
