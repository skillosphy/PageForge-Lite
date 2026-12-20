#include "bplus_tree.h"
#include "buffer_pool.h"
#include "ops_reader.h"
#include "sim_util.h"

#include <gtest/gtest.h>

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using Access = std::pair<int, bool>;  // (page_id, is_write)

std::string GuidePath(const std::string& rel) {
    return std::string(PROJECT_SOURCE_DIR_PATH) + "/Project Guide/Project 15%_2/" + rel;
}

std::vector<Access> ReadExpectedAccesses(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        throw std::runtime_error("Cannot open " + path);
    }
    std::vector<Access> out;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') {
            continue;
        }
        std::istringstream iss(line);
        int page = 0;
        char rw = 0;
        iss >> page >> rw;
        out.emplace_back(page, rw == 'W');
    }
    return out;
}

void RunOps(pageforge::BPlusTree& tree, const std::vector<pageforge::IndexOp>& ops) {
    for (const auto& op : ops) {
        switch (op.type) {
            case pageforge::OpType::kInsert: tree.Insert(op.key); break;
            case pageforge::OpType::kGet: tree.Get(op.key); break;
            case pageforge::OpType::kDelete: tree.Delete(op.key); break;
            case pageforge::OpType::kScan: tree.Scan(op.key, op.hi); break;
        }
    }
}

std::string StructureLine(const pageforge::BPlusTree& t) {
    std::ostringstream oss;
    oss << "btree," << t.Height() << ',' << t.NumNodes() << ',' << t.LeafSplits() << ','
        << t.InternalSplits() << ',' << t.GetsFound() << ',' << t.RangeKeys() << ','
        << t.Accesses();
    return oss.str();
}

TEST(BPlusTreeTest, StartState) {
    pageforge::BPlusTree tree(nullptr);
    EXPECT_EQ(tree.Height(), 1);
    EXPECT_EQ(tree.NumNodes(), 1u);
    EXPECT_EQ(tree.RootPage(), 1);
    EXPECT_TRUE(tree.IsLeaf(1));
    EXPECT_TRUE(tree.NodeKeys(1).empty());
    EXPECT_EQ(tree.NextLeafPage(1), -1);
    EXPECT_EQ(tree.Accesses(), 0u);
}

TEST(BPlusTreeTest, TinyBTreeMatchesExpectedDump) {
    std::vector<Access> got;
    pageforge::BPlusTree tree([&got](int p, bool w) { got.emplace_back(p, w); });
    RunOps(tree, pageforge::ReadOpsFile(GuidePath("traces/idx_tiny_btree.ops")));

    const auto expected = ReadExpectedAccesses(GuidePath("expected/idx_tiny_btree_page_accesses.txt"));
    ASSERT_EQ(got.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        EXPECT_EQ(got[i], expected[i]) << "mismatch at access " << i;
    }
    EXPECT_EQ(StructureLine(tree), "btree,3,9,5,1,1,8,56");
}

TEST(BPlusTreeTest, DuplicateInsertAndLazyDeleteWithEmptyLeafScan) {
    std::vector<Access> got;
    pageforge::BPlusTree tree([&got](int p, bool w) { got.emplace_back(p, w); });

    for (int k : {10, 20, 30, 40, 50}) {
        tree.Insert(k);
    }
    // Root is page 3 with [40] -> leaves 1 [10,20,30] and 2 [40,50].
    EXPECT_EQ(tree.RootPage(), 3);
    EXPECT_EQ(tree.ChildPages(3), (std::vector<int>{1, 2}));
    EXPECT_EQ(tree.NextLeafPage(1), 2);

    got.clear();
    tree.Insert(20);  // duplicate: R root 3, W leaf 1, no split
    EXPECT_EQ(got, (std::vector<Access>{{3, false}, {1, true}}));
    EXPECT_EQ(tree.NodeKeys(1), (std::vector<int>{10, 20, 30}));

    got.clear();
    EXPECT_FALSE(tree.Delete(99));  // missing: R root 3, R leaf 2
    EXPECT_EQ(got, (std::vector<Access>{{3, false}, {2, false}}));

    // Lazy delete all keys in leaf 1 (no merge/borrow) and verify scan crosses empty leaf.
    EXPECT_TRUE(tree.Delete(10));
    EXPECT_TRUE(tree.Delete(20));
    EXPECT_TRUE(tree.Delete(30));
    EXPECT_TRUE(tree.NodeKeys(1).empty());
    EXPECT_EQ(tree.Height(), 2);
    EXPECT_EQ(tree.NumNodes(), 3u);

    EXPECT_EQ(tree.Scan(5, 45), 1u);  // only 40 is in [5, 45]
    EXPECT_EQ(tree.RangeKeys(), 1u);
}

TEST(BPlusTreeTest, RangeScanStopsOnlyAfterSeeingKeyAboveHi) {
    std::vector<Access> got;
    pageforge::BPlusTree tree([&got](int p, bool w) { got.emplace_back(p, w); });
    for (int k : {1, 2, 3, 4, 5}) {
        tree.Insert(k);
    }
    // Leaves: page 1 [1,2,3], page 2 [4,5]; root: page 3 [4].
    got.clear();
    EXPECT_EQ(tree.Scan(1, 3), 3u);
    // Every key in leaf 1 is <= 3 and next leaf (2) exists -> reads leaf 2 and sees 4 > 3.
    EXPECT_EQ(got, (std::vector<Access>{{3, false}, {1, false}, {2, false}}));

    got.clear();
    EXPECT_EQ(tree.Scan(1, 2), 2u);
    // Leaf 1 contains 3 > 2 -> stops before reading leaf 2.
    EXPECT_EQ(got, (std::vector<Access>{{3, false}, {1, false}}));
}

TEST(BPlusTreeTest, LargeOpsRunThroughBufferPool) {
    for (const char* file : {"traces/idx_point.ops", "traces/idx_range.ops"}) {
        const auto ops = pageforge::ReadOpsFile(GuidePath(file));
        for (const char* policy : {"lru", "clock", "lru2", "arc"}) {
            for (std::size_t frames : {32u, 128u}) {
                pageforge::BufferPool pool(frames, pageforge::CreatePolicy(policy, frames));
                pageforge::BPlusTree tree([&pool](int p, bool w) { pool.Access(p, w); });
                RunOps(tree, ops);

                const auto& s = pool.Stats();
                EXPECT_EQ(s.hits + s.misses, tree.Accesses()) << file << " " << policy << " " << frames;
                EXPECT_EQ(tree.NumNodes(),
                          1u + tree.LeafSplits() + tree.InternalSplits() +
                              static_cast<std::size_t>(tree.Height() - 1));
                EXPECT_GT(tree.GetsFound(), 0u);
            }
        }
    }
}

} // namespace
