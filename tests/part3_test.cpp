#include "buffer_pool.h"
#include "extendible_hash.h"
#include "ops_reader.h"
#include "sim_util.h"

#include <gtest/gtest.h>

#include <cstdio>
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

void RunOps(pageforge::ExtendibleHash& index, const std::vector<pageforge::IndexOp>& ops) {
    for (const auto& op : ops) {
        switch (op.type) {
            case pageforge::OpType::kInsert: index.Insert(op.key); break;
            case pageforge::OpType::kGet: index.Get(op.key); break;
            case pageforge::OpType::kDelete: index.Delete(op.key); break;
            case pageforge::OpType::kScan: FAIL() << "scan in hash ops file";
        }
    }
}

std::string StructureLine(const pageforge::ExtendibleHash& h) {
    std::ostringstream oss;
    oss << "hash," << h.GlobalDepth() << ',' << h.NumBuckets() << ',' << h.Splits() << ','
        << h.Doublings() << ',' << h.GetsFound() << ',' << h.Accesses();
    return oss.str();
}

TEST(OpsReaderTest, ReadsTinyHashOps) {
    const auto ops = pageforge::ReadOpsFile(GuidePath("traces/idx_tiny_hash.ops"));
    ASSERT_EQ(ops.size(), 11u);
    EXPECT_EQ(ops[0].type, pageforge::OpType::kInsert);
    EXPECT_EQ(ops[0].key, 4);
    EXPECT_EQ(ops[7].type, pageforge::OpType::kGet);
    EXPECT_EQ(ops[7].key, 12);
    EXPECT_EQ(ops[9].type, pageforge::OpType::kDelete);
    EXPECT_EQ(ops[9].key, 8);
}

TEST(OpsReaderTest, ParsesScanAndRejectsBadLines) {
    const std::string tmp = std::string(PROJECT_SOURCE_DIR_PATH) + "/build/test_tmp.ops";
    {
        std::ofstream out(tmp);
        out << "# comment\n\nS 10 20\n";
    }
    const auto ops = pageforge::ReadOpsFile(tmp);
    ASSERT_EQ(ops.size(), 1u);
    EXPECT_EQ(ops[0].type, pageforge::OpType::kScan);
    EXPECT_EQ(ops[0].key, 10);
    EXPECT_EQ(ops[0].hi, 20);

    {
        std::ofstream out(tmp);
        out << "X 5\n";
    }
    EXPECT_THROW(pageforge::ReadOpsFile(tmp), std::runtime_error);
    {
        std::ofstream out(tmp);
        out << "S 5\n";
    }
    EXPECT_THROW(pageforge::ReadOpsFile(tmp), std::runtime_error);
    std::remove(tmp.c_str());
}

TEST(ExtendibleHashTest, StartState) {
    pageforge::ExtendibleHash h(nullptr);
    EXPECT_EQ(h.GlobalDepth(), 1);
    EXPECT_EQ(h.NumBuckets(), 2u);
    EXPECT_EQ(h.DirectoryPages(), (std::vector<int>{1, 2}));
    EXPECT_EQ(h.LocalDepth(1), 1);
    EXPECT_EQ(h.LocalDepth(2), 1);
    EXPECT_EQ(h.Accesses(), 0u);  // creating the starting pages is not counted
}

TEST(ExtendibleHashTest, TinyHashMatchesExpectedDump) {
    std::vector<Access> got;
    pageforge::ExtendibleHash h([&got](int p, bool w) { got.emplace_back(p, w); });
    RunOps(h, pageforge::ReadOpsFile(GuidePath("traces/idx_tiny_hash.ops")));

    const auto expected = ReadExpectedAccesses(GuidePath("expected/idx_tiny_hash_page_accesses.txt"));
    ASSERT_EQ(got.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        EXPECT_EQ(got[i], expected[i]) << "mismatch at access " << i;
    }
    EXPECT_EQ(StructureLine(h), "hash,3,4,2,2,1,30");
}

TEST(ExtendibleHashTest, SplitDoublesDirectoryAndRedirectsPointers) {
    pageforge::ExtendibleHash h(nullptr);
    for (int k : {4, 8, 12, 16, 20}) {
        h.Insert(k);
    }
    // Global depth 3: slots 0..7. Bucket 1 (local 3) owns slot 0, bucket 4 (local 3) slot 4,
    // bucket 3 (local 2) slots 2 and 6, bucket 2 (local 1) all odd slots.
    EXPECT_EQ(h.DirectoryPages(), (std::vector<int>{1, 2, 3, 2, 4, 2, 3, 2}));
    EXPECT_EQ(h.LocalDepth(1), 3);
    EXPECT_EQ(h.LocalDepth(2), 1);
    EXPECT_EQ(h.LocalDepth(3), 2);
    EXPECT_EQ(h.LocalDepth(4), 3);
    EXPECT_EQ(h.BucketKeys(1), (std::vector<int>{8, 16}));
    EXPECT_EQ(h.BucketKeys(4), (std::vector<int>{4, 12, 20}));
    EXPECT_TRUE(h.BucketKeys(3).empty());
}

TEST(ExtendibleHashTest, SplitWithoutDoublingWhenLocalDepthBelowGlobal) {
    pageforge::ExtendibleHash h(nullptr);
    for (int k : {4, 8, 12, 16, 20}) {
        h.Insert(k);
    }
    // Fill bucket 2 (odd keys, local depth 1 < global depth 3).
    for (int k : {1, 3, 5, 7}) {
        h.Insert(k);
    }
    const auto doublings_before = h.Doublings();
    h.Insert(9);  // bucket 2 full -> split on bit 1 without doubling
    EXPECT_EQ(h.Doublings(), doublings_before);
    EXPECT_EQ(h.GlobalDepth(), 3);
    EXPECT_EQ(h.Splits(), 3u);
    EXPECT_EQ(h.NumBuckets(), 5u);
    EXPECT_EQ(h.LocalDepth(2), 2);
    EXPECT_EQ(h.LocalDepth(5), 2);
    EXPECT_EQ(h.BucketKeys(2), (std::vector<int>{1, 5, 9}));
    EXPECT_EQ(h.BucketKeys(5), (std::vector<int>{3, 7}));
    EXPECT_EQ(h.DirectoryPages(), (std::vector<int>{1, 2, 3, 5, 4, 2, 3, 5}));
}

TEST(ExtendibleHashTest, DuplicateInsertAndDeleteAccessPatterns) {
    std::vector<Access> got;
    pageforge::ExtendibleHash h([&got](int p, bool w) { got.emplace_back(p, w); });
    h.Insert(6);
    h.Insert(6);  // exists: R dir, W bucket, no duplicate stored
    EXPECT_EQ(h.BucketKeys(1), (std::vector<int>{6}));
    EXPECT_FALSE(h.Delete(7));  // missing: R dir, R bucket
    EXPECT_TRUE(h.Delete(6));   // found: R dir, W bucket
    EXPECT_FALSE(h.Get(6));
    const std::vector<Access> expected = {
        {0, false}, {1, true}, {0, false}, {1, true}, {0, false}, {2, false},
        {0, false}, {1, true}, {0, false}, {1, false},
    };
    EXPECT_EQ(got, expected);
    EXPECT_EQ(h.GetsFound(), 0u);
}

TEST(ExtendibleHashTest, IdxPointRunsThroughBufferPool) {
    const auto ops = pageforge::ReadOpsFile(GuidePath("traces/idx_point.ops"));
    for (const char* policy : {"lru", "clock", "lru2", "arc"}) {
        for (std::size_t frames : {32u, 128u}) {
            pageforge::BufferPool pool(frames, pageforge::CreatePolicy(policy, frames));
            pageforge::ExtendibleHash h([&pool](int p, bool w) { pool.Access(p, w); });
            RunOps(h, ops);
            const auto& s = pool.Stats();
            EXPECT_EQ(s.hits + s.misses, h.Accesses()) << policy << " " << frames;
            EXPECT_EQ(h.NumBuckets(), h.Splits() + 2);
            EXPECT_GT(h.GetsFound(), 0u);
        }
    }
}

} // namespace
