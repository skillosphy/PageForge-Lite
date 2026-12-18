#include "arc_policy.h"
#include "buffer_pool.h"
#include "clock_policy.h"
#include "lru2_policy.h"
#include "trace_reader.h"

#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>

namespace {

std::string TinyTracePath() {
    return std::string(PROJECT_SOURCE_DIR_PATH) + "/Project Guide/Project 15%_2/traces/tiny.trace";
}

TEST(ClockPolicyTest, FillsFramesInOrderAndUsesSecondChance) {
    pageforge::ClockPolicy clock(3);
    EXPECT_EQ(clock.Size(), 0u);
    EXPECT_THROW(clock.Evict(), std::logic_error);

    clock.RecordAccess(10);
    clock.RecordAccess(20);
    clock.RecordAccess(30);
    EXPECT_EQ(clock.Size(), 3u);

    // All three have ref_bit=1; hand starts at 0, clears all three, evicts frame 0 (page 10).
    EXPECT_EQ(clock.Evict(), 10);
    clock.Remove(10);
    EXPECT_EQ(clock.Size(), 2u);

    // New page 40 takes frame 0; hand advances to frame 1.
    clock.RecordAccess(40);
    EXPECT_EQ(clock.Size(), 3u);

    // Hit on page 20 (frame 1) sets its ref_bit=1; frame 2 (page 30) still has ref_bit=0.
    clock.RecordAccess(20);
    EXPECT_EQ(clock.Evict(), 30);
}

TEST(Lru2PolicyTest, EvictsSingleAccessPagesBeforeTwoAccessPages) {
    pageforge::Lru2Policy lru2;
    EXPECT_EQ(lru2.Size(), 0u);
    EXPECT_THROW(lru2.Evict(), std::logic_error);

    lru2.RecordAccess(1); // tick 0 (1 access)
    lru2.RecordAccess(2); // tick 1 (1 access)
    lru2.RecordAccess(1); // tick 2 (2 accesses: second_recent=0)
    lru2.RecordAccess(3); // tick 3 (1 access)

    // Page 2 and 3 have < 2 accesses; page 2 has earliest first access (tick 1 < 3).
    EXPECT_EQ(lru2.Evict(), 2);
    lru2.Remove(2);

    // Next victim is page 3 (only 1 access), even though page 1's second_recent is 0.
    EXPECT_EQ(lru2.Evict(), 3);
    lru2.Remove(3);

    // Only page 1 remains.
    EXPECT_EQ(lru2.Evict(), 1);
}

TEST(Lru2PolicyTest, DeletesHistoryOnEviction) {
    pageforge::Lru2Policy lru2;
    lru2.RecordAccess(1); // tick 0
    lru2.RecordAccess(1); // tick 1
    lru2.Remove(1);

    // Re-inserting page 1 starts fresh with 1 access.
    lru2.RecordAccess(2); // tick 2
    lru2.RecordAccess(2); // tick 3 (2 accesses)
    lru2.RecordAccess(1); // tick 4 (1 access)

    EXPECT_EQ(lru2.Evict(), 1);
}

TEST(ArcPolicyTest, DropsT1PageWithoutGhostWhenT1FullAndB1Empty) {
    pageforge::BufferPool pool(2, std::make_unique<pageforge::ArcPolicy>(2));

    // Load 1, 2 -> T1=[2, 1], T2=[], B1=[], B2=[] (|T1| == c, B1 empty).
    pool.Access(1, false);
    pool.Access(2, false);

    // Load 3 -> evicts 1 without placing it in B1; load 4 -> evicts 2.
    pool.Access(3, false);
    pool.Access(4, false);

    // Accessing 1 again should be a miss (not a B1 ghost hit) and evict 3.
    pool.Access(1, false);
    EXPECT_EQ(pool.Stats().hits, 0u);
    EXPECT_EQ(pool.Stats().misses, 5u);
    EXPECT_EQ(pool.Stats().evictions, 3u);
}

TEST(BufferPoolPart2Test, ClockMatchesTinyTraceTable5) {
    const auto accesses = pageforge::ReadTraceFile(TinyTracePath());
    pageforge::BufferPool pool(3, std::make_unique<pageforge::ClockPolicy>(3));
    for (const auto& access : accesses) {
        pool.Access(access.page_id, access.is_write);
    }

    const auto& stats = pool.Stats();
    EXPECT_EQ(stats.hits, 3u);
    EXPECT_EQ(stats.misses, 21u);
    EXPECT_EQ(stats.evictions, 18u);
    EXPECT_EQ(stats.writebacks, 4u);
    EXPECT_NEAR(stats.HitRatio(), 0.1250, 1e-4);
}

TEST(BufferPoolPart2Test, Lru2MatchesTinyTraceTable5) {
    const auto accesses = pageforge::ReadTraceFile(TinyTracePath());
    pageforge::BufferPool pool(3, std::make_unique<pageforge::Lru2Policy>());
    for (const auto& access : accesses) {
        pool.Access(access.page_id, access.is_write);
    }

    const auto& stats = pool.Stats();
    EXPECT_EQ(stats.hits, 9u);
    EXPECT_EQ(stats.misses, 15u);
    EXPECT_EQ(stats.evictions, 12u);
    EXPECT_EQ(stats.writebacks, 3u);
    EXPECT_NEAR(stats.HitRatio(), 0.3750, 1e-4);
}

TEST(BufferPoolPart2Test, ArcMatchesTinyTraceTable5) {
    const auto accesses = pageforge::ReadTraceFile(TinyTracePath());
    pageforge::BufferPool pool(3, std::make_unique<pageforge::ArcPolicy>(3));
    for (const auto& access : accesses) {
        pool.Access(access.page_id, access.is_write);
    }

    const auto& stats = pool.Stats();
    EXPECT_EQ(stats.hits, 6u);
    EXPECT_EQ(stats.misses, 18u);
    EXPECT_EQ(stats.evictions, 15u);
    EXPECT_EQ(stats.writebacks, 4u);
    EXPECT_NEAR(stats.HitRatio(), 0.2500, 1e-4);
}

} // namespace
