#include "buffer_pool.h"
#include "lru_policy.h"
#include "trace_reader.h"

#include <gtest/gtest.h>

#include <cstdio>
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

std::string TinyTracePath() {
    return std::string(PROJECT_SOURCE_DIR_PATH) + "/Project Guide/Project 15%_2/traces/tiny.trace";
}

TEST(TraceReaderTest, ReadsTinyTrace) {
    const auto accesses = pageforge::ReadTraceFile(TinyTracePath());
    ASSERT_EQ(accesses.size(), 24u);
    EXPECT_EQ(accesses.front().page_id, 1);
    EXPECT_FALSE(accesses.front().is_write);
    EXPECT_EQ(accesses[2].page_id, 3);
    EXPECT_TRUE(accesses[2].is_write);
    EXPECT_EQ(accesses.back().page_id, 1);
    EXPECT_FALSE(accesses.back().is_write);
}

TEST(TraceReaderTest, SkipsCommentsAndBlankLines) {
    const std::string tmp_path = std::string(PROJECT_SOURCE_DIR_PATH) + "/build/test_tmp.trace";
    {
        std::ofstream out(tmp_path);
        out << "# header comment\n\n   # indented comment\n10 R\n20 W\n";
    }
    const auto accesses = pageforge::ReadTraceFile(tmp_path);
    std::remove(tmp_path.c_str());

    ASSERT_EQ(accesses.size(), 2u);
    EXPECT_EQ(accesses[0].page_id, 10);
    EXPECT_FALSE(accesses[0].is_write);
    EXPECT_EQ(accesses[1].page_id, 20);
    EXPECT_TRUE(accesses[1].is_write);
}

TEST(TraceReaderTest, RejectsMissingFile) {
    EXPECT_THROW(pageforge::ReadTraceFile("/nonexistent/path/does_not_exist.trace"), std::runtime_error);
}

TEST(LruPolicyTest, EvictsLeastRecentlyUsedAndRespectsHits) {
    pageforge::LruPolicy lru;
    EXPECT_EQ(lru.Size(), 0u);
    EXPECT_THROW(lru.Evict(), std::logic_error);

    lru.RecordAccess(1);
    lru.RecordAccess(2);
    lru.RecordAccess(3);
    EXPECT_EQ(lru.Size(), 3u);
    EXPECT_EQ(lru.Evict(), 1);

    // Accessing page 1 moves it to most recent, so page 2 becomes LRU.
    lru.RecordAccess(1);
    EXPECT_EQ(lru.Evict(), 2);

    lru.Remove(2);
    EXPECT_EQ(lru.Size(), 2u);
    EXPECT_EQ(lru.Evict(), 3);
}

TEST(BufferPoolLruTest, MatchesTinyTraceExpectedTable5) {
    const auto accesses = pageforge::ReadTraceFile(TinyTracePath());
    pageforge::BufferPool pool(3, std::make_unique<pageforge::LruPolicy>());
    for (const auto& access : accesses) {
        pool.Access(access.page_id, access.is_write);
    }

    const auto& stats = pool.Stats();
    EXPECT_EQ(stats.hits, 4u);
    EXPECT_EQ(stats.misses, 20u);
    EXPECT_EQ(stats.evictions, 17u);
    EXPECT_EQ(stats.writebacks, 4u);
    EXPECT_NEAR(stats.HitRatio(), 4.0 / 24.0, 1e-9);
}

TEST(BufferPoolLruTest, DirtyWriteOnHitAndClearOnEviction) {
    pageforge::BufferPool pool(2, std::make_unique<pageforge::LruPolicy>());

    // Load 1 (R), load 2 (R), hit 1 (W) -> 1 is dirty and MRU, 2 is LRU.
    pool.Access(1, false);
    pool.Access(2, false);
    pool.Access(1, true);

    // Load 3 (R) -> evicts 2 (clean).
    pool.Access(3, false);
    EXPECT_EQ(pool.Stats().evictions, 1u);
    EXPECT_EQ(pool.Stats().writebacks, 0u);

    // Load 4 (R) -> evicts 1 (dirty -> writeback).
    pool.Access(4, false);
    EXPECT_EQ(pool.Stats().evictions, 2u);
    EXPECT_EQ(pool.Stats().writebacks, 1u);

    // Re-load 1 (R) -> evicts 3 (clean); 1 is now clean in pool.
    pool.Access(1, false);
    // Load 5 (R) -> evicts 4 (clean); 1 still in pool.
    pool.Access(5, false);
    // Load 6 (R) -> evicts 1 (clean, not dirty from earlier residency).
    pool.Access(6, false);
    EXPECT_EQ(pool.Stats().evictions, 5u);
    EXPECT_EQ(pool.Stats().writebacks, 1u);
}

TEST(BufferPoolLruTest, ResidentPagesAtEndNotFlushed) {
    pageforge::BufferPool pool(3, std::make_unique<pageforge::LruPolicy>());
    pool.Access(1, true);
    pool.Access(2, true);
    pool.Access(3, true);

    EXPECT_EQ(pool.Stats().hits, 0u);
    EXPECT_EQ(pool.Stats().misses, 3u);
    EXPECT_EQ(pool.Stats().evictions, 0u);
    EXPECT_EQ(pool.Stats().writebacks, 0u);
}

} // namespace
