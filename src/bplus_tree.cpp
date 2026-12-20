#include "bplus_tree.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace pageforge {

BPlusTree::BPlusTree(PageAccessFn on_access) : on_access_(std::move(on_access)) {
    // Start state (not counted as accesses): root is an empty leaf on page 1;
    // next new page ID is 2.
    Node root;
    root.page_id = 1;
    root.is_leaf = true;
    nodes_.push_back(std::move(root));
    root_idx_ = 0;
}

void BPlusTree::Touch(int page_id, bool is_write) {
    ++accesses_;
    if (on_access_) {
        on_access_(page_id, is_write);
    }
}

std::size_t BPlusTree::ChildSlot(const Node& node, int key) const {
    // Count keys less than or equal to `key`.
    auto it = std::upper_bound(node.keys.begin(), node.keys.end(), key);
    return static_cast<std::size_t>(it - node.keys.begin());
}

std::size_t BPlusTree::FindLeafWithPath(int key, std::vector<std::size_t>& internal_path) {
    internal_path.clear();
    std::size_t curr = root_idx_;
    while (!nodes_[curr].is_leaf) {
        Touch(nodes_[curr].page_id, false);
        internal_path.push_back(curr);
        const std::size_t slot = ChildSlot(nodes_[curr], key);
        curr = nodes_[curr].children[slot];
    }
    return curr;
}

void BPlusTree::Insert(int key) {
    std::vector<std::size_t> internal_path;
    const std::size_t leaf_idx = FindLeafWithPath(key, internal_path);

    Touch(nodes_[leaf_idx].page_id, true);
    auto& leaf_keys = nodes_[leaf_idx].keys;
    auto pos = std::lower_bound(leaf_keys.begin(), leaf_keys.end(), key);
    if (pos != leaf_keys.end() && *pos == key) {
        return;
    }
    leaf_keys.insert(pos, key);

    if (leaf_keys.size() <= kMaxKeys) {
        return;
    }

    // Leaf has 5 keys: left keeps first 3, new right leaf takes last 2 and old next-leaf.
    Node right;
    right.page_id = next_page_id_++;
    right.is_leaf = true;
    right.keys.assign(nodes_[leaf_idx].keys.begin() + 3, nodes_[leaf_idx].keys.end());
    right.next_leaf = nodes_[leaf_idx].next_leaf;

    const std::size_t right_idx = nodes_.size();
    nodes_.push_back(std::move(right));

    nodes_[leaf_idx].keys.resize(3);
    nodes_[leaf_idx].next_leaf = right_idx;

    ++leaf_splits_;
    Touch(nodes_[right_idx].page_id, true);

    const int separator = nodes_[right_idx].keys.front();
    InsertIntoParent(internal_path, leaf_idx, separator, right_idx);
}

void BPlusTree::InsertIntoParent(const std::vector<std::size_t>& internal_path,
                                 std::size_t left_idx,
                                 int separator,
                                 std::size_t right_idx) {
    std::size_t child_left = left_idx;
    std::size_t child_right = right_idx;
    int push_key = separator;

    for (std::size_t depth = internal_path.size(); depth > 0; --depth) {
        const std::size_t parent_idx = internal_path[depth - 1];
        Touch(nodes_[parent_idx].page_id, true);

        // Insert separator after the pointer to child_left.
        auto& p_children = nodes_[parent_idx].children;
        auto child_it = std::find(p_children.begin(), p_children.end(), child_left);
        if (child_it == p_children.end()) {
            throw std::logic_error("Left child missing from parent during split");
        }
        const auto key_pos = static_cast<std::ptrdiff_t>(child_it - p_children.begin());
        nodes_[parent_idx].keys.insert(nodes_[parent_idx].keys.begin() + key_pos, push_key);
        p_children.insert(child_it + 1, child_right);

        if (nodes_[parent_idx].keys.size() <= kMaxKeys) {
            return;
        }

        // Parent internal node has 5 keys: left keeps first 2, middle moves up,
        // new right internal node takes last 2 keys and matching 3 children.
        const int middle_key = nodes_[parent_idx].keys[2];

        Node right_internal;
        right_internal.page_id = next_page_id_++;
        right_internal.is_leaf = false;
        right_internal.keys.assign(nodes_[parent_idx].keys.begin() + 3,
                                   nodes_[parent_idx].keys.end());
        right_internal.children.assign(nodes_[parent_idx].children.begin() + 3,
                                       nodes_[parent_idx].children.end());

        const std::size_t new_right_idx = nodes_.size();
        nodes_.push_back(std::move(right_internal));

        nodes_[parent_idx].keys.resize(2);
        nodes_[parent_idx].children.resize(3);

        ++internal_splits_;
        Touch(nodes_[new_right_idx].page_id, true);

        child_left = parent_idx;
        child_right = new_right_idx;
        push_key = middle_key;
    }

    // The split propagated past the current root: create a new root with one key.
    Node new_root;
    new_root.page_id = next_page_id_++;
    new_root.is_leaf = false;
    new_root.keys = {push_key};
    new_root.children = {child_left, child_right};

    const std::size_t new_root_idx = nodes_.size();
    nodes_.push_back(std::move(new_root));
    root_idx_ = new_root_idx;
    ++height_;

    Touch(nodes_[new_root_idx].page_id, true);
}

bool BPlusTree::Get(int key) {
    std::vector<std::size_t> internal_path;
    const std::size_t leaf_idx = FindLeafWithPath(key, internal_path);
    Touch(nodes_[leaf_idx].page_id, false);

    const auto& keys = nodes_[leaf_idx].keys;
    const bool found = std::binary_search(keys.begin(), keys.end(), key);
    if (found) {
        ++gets_found_;
    }
    return found;
}

bool BPlusTree::Delete(int key) {
    std::vector<std::size_t> internal_path;
    const std::size_t leaf_idx = FindLeafWithPath(key, internal_path);

    auto& keys = nodes_[leaf_idx].keys;
    auto pos = std::lower_bound(keys.begin(), keys.end(), key);
    if (pos == keys.end() || *pos != key) {
        Touch(nodes_[leaf_idx].page_id, false);
        return false;
    }

    keys.erase(pos);
    Touch(nodes_[leaf_idx].page_id, true);
    return true;
}

std::uint64_t BPlusTree::Scan(int lo, int hi) {
    std::vector<std::size_t> internal_path;
    std::size_t curr = FindLeafWithPath(lo, internal_path);
    Touch(nodes_[curr].page_id, false);

    std::uint64_t count = 0;
    while (true) {
        const Node& leaf = nodes_[curr];
        for (int k : leaf.keys) {
            if (k > hi) {
                range_keys_ += count;
                return count;
            }
            if (k >= lo) {
                ++count;
            }
        }
        if (leaf.next_leaf == kNoLeaf) {
            break;
        }
        curr = leaf.next_leaf;
        Touch(nodes_[curr].page_id, false);
    }

    range_keys_ += count;
    return count;
}

std::size_t BPlusTree::NodeIndexByPage(int page_id) const {
    for (std::size_t i = 0; i < nodes_.size(); ++i) {
        if (nodes_[i].page_id == page_id) {
            return i;
        }
    }
    throw std::out_of_range("No B+tree node on page " + std::to_string(page_id));
}

bool BPlusTree::IsLeaf(int page_id) const {
    return nodes_[NodeIndexByPage(page_id)].is_leaf;
}

const std::vector<int>& BPlusTree::NodeKeys(int page_id) const {
    return nodes_[NodeIndexByPage(page_id)].keys;
}

std::vector<int> BPlusTree::ChildPages(int page_id) const {
    const Node& node = nodes_[NodeIndexByPage(page_id)];
    std::vector<int> pages;
    pages.reserve(node.children.size());
    for (std::size_t child_idx : node.children) {
        pages.push_back(nodes_[child_idx].page_id);
    }
    return pages;
}

int BPlusTree::NextLeafPage(int page_id) const {
    const std::size_t next = nodes_[NodeIndexByPage(page_id)].next_leaf;
    return next == kNoLeaf ? -1 : nodes_[next].page_id;
}

} // namespace pageforge
