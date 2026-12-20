#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace pageforge {

/// Callback invoked for every page touch: (page_id, is_write).
using PageAccessFn = std::function<void(int, bool)>;

/// In-memory B+tree index whose internal and leaf nodes each live on one page
/// (Section 3, Table 3). Every node access is reported through `on_access`.
class BPlusTree {
public:
    static constexpr std::size_t kMaxKeys = 4;

    explicit BPlusTree(PageAccessFn on_access);

    void Insert(int key);
    /// Returns true if the key is present.
    bool Get(int key);
    /// Returns true if the key was found and removed (lazy delete; no merge/borrow).
    bool Delete(int key);
    /// Counts keys in [lo, hi] inclusive, returning the count for this scan.
    std::uint64_t Scan(int lo, int hi);

    int Height() const { return height_; }
    std::size_t NumNodes() const { return nodes_.size(); }
    std::uint64_t LeafSplits() const { return leaf_splits_; }
    std::uint64_t InternalSplits() const { return internal_splits_; }
    std::uint64_t GetsFound() const { return gets_found_; }
    std::uint64_t RangeKeys() const { return range_keys_; }
    std::uint64_t Accesses() const { return accesses_; }

    // Inspection helpers for unit tests.
    int RootPage() const { return nodes_[root_idx_].page_id; }
    bool IsLeaf(int page_id) const;
    const std::vector<int>& NodeKeys(int page_id) const;
    std::vector<int> ChildPages(int page_id) const;
    int NextLeafPage(int page_id) const;

private:
    struct Node {
        int page_id = 0;
        bool is_leaf = true;
        std::vector<int> keys;
        // For internal nodes: child indices into nodes_ (size == keys.size() + 1).
        std::vector<std::size_t> children;
        // For leaf nodes: index into nodes_ of next leaf, or kNoLeaf.
        std::size_t next_leaf = static_cast<std::size_t>(-1);
    };

    static constexpr std::size_t kNoLeaf = static_cast<std::size_t>(-1);

    void Touch(int page_id, bool is_write);
    std::size_t ChildSlot(const Node& node, int key) const;
    std::size_t FindLeafWithPath(int key, std::vector<std::size_t>& internal_path);
    void InsertIntoParent(const std::vector<std::size_t>& internal_path,
                          std::size_t left_idx,
                          int separator,
                          std::size_t right_idx);
    std::size_t NodeIndexByPage(int page_id) const;

    PageAccessFn on_access_;
    std::vector<Node> nodes_;
    std::size_t root_idx_ = 0;
    int next_page_id_ = 2;
    int height_ = 1;

    std::uint64_t leaf_splits_ = 0;
    std::uint64_t internal_splits_ = 0;
    std::uint64_t gets_found_ = 0;
    std::uint64_t range_keys_ = 0;
    std::uint64_t accesses_ = 0;
};

} // namespace pageforge
