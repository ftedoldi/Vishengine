#include "DataStructures/RangeAllocator.h"

#include <gtest/gtest.h>

#include <random>
#include <vector>

namespace {

RangeAllocator MakeAllocator(const uint32_t capacity) {
    RangeAllocator allocator{};
    allocator.Grow(capacity);
    return allocator;
}

}

TEST(RangeAllocator, IsEmptyUntilItGrows) {
    RangeAllocator allocator{};
    EXPECT_FALSE(allocator.Allocate(1).has_value());
    allocator.Grow(10);
    EXPECT_EQ(allocator.GetCapacity(), 10u);
    EXPECT_EQ(allocator.GetFreeSize(), 10u);
    EXPECT_EQ(allocator.Allocate(10), 0u);
    EXPECT_EQ(allocator.GetFreeSize(), 0u);
}

TEST(RangeAllocator, RangesAreContiguousAndDoNotOverlap) {
    auto allocator{MakeAllocator(100)};
    EXPECT_EQ(allocator.Allocate(30), 0u);
    EXPECT_EQ(allocator.Allocate(50), 30u);
    EXPECT_FALSE(allocator.Allocate(21).has_value());
    EXPECT_EQ(allocator.Allocate(20), 80u);
}

TEST(RangeAllocator, FreedRangesAreReused) {
    auto allocator{MakeAllocator(100)};
    static_cast<void>(allocator.Allocate(40));
    const auto middle{*allocator.Allocate(20)};
    static_cast<void>(allocator.Allocate(40));
    allocator.Free(middle, 20);
    EXPECT_FALSE(allocator.Allocate(21).has_value());
    EXPECT_EQ(allocator.Allocate(5), middle);
    EXPECT_EQ(allocator.Allocate(15), middle + 5);
}

// The neighbours of a freed range can be free on either side, on both or on none.
class RangeAllocatorMerge : public testing::TestWithParam<std::vector<int>> {};

TEST_P(RangeAllocatorMerge, AdjacentFreeRangesAreMergedInAnyOrder) {
    auto allocator{MakeAllocator(50)};
    for (int i{0}; i < 5; ++i) {
        static_cast<void>(allocator.Allocate(10));
    }
    for (const int i : GetParam()) {
        allocator.Free(static_cast<uint32_t>(i) * 10, 10);
    }
    EXPECT_EQ(allocator.GetFragmentCount(), 1u);
    EXPECT_EQ(allocator.Allocate(50), 0u);
}

INSTANTIATE_TEST_SUITE_P(Orders, RangeAllocatorMerge,
                         testing::Values(std::vector{0, 1, 2, 3, 4}, std::vector{4, 3, 2, 1, 0}, std::vector{0, 2, 4, 1, 3}, std::vector{2, 0, 4, 3, 1}));

TEST(RangeAllocator, SeparateFreeRangesAreNotMerged) {
    auto allocator{MakeAllocator(30)};
    for (int i{0}; i < 3; ++i) {
        static_cast<void>(allocator.Allocate(10));
    }
    allocator.Free(0, 10);
    allocator.Free(20, 10);
    EXPECT_EQ(allocator.GetFragmentCount(), 2u);
    EXPECT_FALSE(allocator.Allocate(11).has_value());
}

TEST(RangeAllocator, GrowingExtendsTheLastFreeRange) {
    auto allocator{MakeAllocator(10)};
    static_cast<void>(allocator.Allocate(4));
    allocator.Grow(30);
    EXPECT_EQ(allocator.GetFragmentCount(), 1u);
    EXPECT_EQ(allocator.Allocate(26), 4u);
}

TEST(RangeAllocator, TheUsedEndIsAfterTheLastAllocatedRange) {
    RangeAllocator allocator{};
    EXPECT_EQ(allocator.GetUsedEnd(), 0u);
    allocator.Grow(100);
    EXPECT_EQ(allocator.GetUsedEnd(), 0u);
    const auto first{allocator.Allocate(30)};
    const auto second{allocator.Allocate(20)};
    EXPECT_EQ(allocator.GetUsedEnd(), 50u);
    // A free range before an allocated one does not move the end: the ranges stay where they are.
    allocator.Free(*first, 30);
    EXPECT_EQ(allocator.GetUsedEnd(), 50u);
    allocator.Free(*second, 20);
    EXPECT_EQ(allocator.GetUsedEnd(), 0u);
    // With nothing free at the end, it is the capacity.
    static_cast<void>(allocator.Allocate(100));
    EXPECT_EQ(allocator.GetUsedEnd(), 100u);
}

TEST(RangeAllocator, GrowingToTheSameCapacityChangesNothing) {
    auto allocator{MakeAllocator(10)};
    allocator.Grow(10);
    EXPECT_EQ(allocator.GetFreeSize(), 10u);
}

TEST(RangeAllocator, SurvivesRandomUse) {
    std::mt19937 random{12};
    auto allocator{MakeAllocator(1000)};
    std::vector<bool> isUsed(1000, false);
    std::vector<std::pair<uint32_t, uint32_t>> ranges{};
    uint32_t usedSize{0};
    for (int step{0}; step < 20000; ++step) {
        if (random() % 2 == 0) {
            const uint32_t size{static_cast<uint32_t>(random() % 60) + 1};
            if (const auto offset{allocator.Allocate(size)}) {
                for (uint32_t i{*offset}; i < *offset + size; ++i) {
                    ASSERT_FALSE(isUsed[i]) << "overlapping ranges";
                    isUsed[i] = true;
                }
                ranges.emplace_back(*offset, size);
                usedSize += size;
            }
        } else if (!ranges.empty()) {
            const auto index{random() % ranges.size()};
            const auto [offset, size]{ranges[index]};
            for (uint32_t i{offset}; i < offset + size; ++i) {
                isUsed[i] = false;
            }
            allocator.Free(offset, size);
            usedSize -= size;
            ranges[index] = ranges.back();
            ranges.pop_back();
        }
        ASSERT_EQ(allocator.GetFreeSize(), 1000u - usedSize);
    }
    for (const auto& [offset, size] : ranges) {
        allocator.Free(offset, size);
    }
    EXPECT_EQ(allocator.GetFragmentCount(), 1u);
    EXPECT_EQ(allocator.Allocate(1000), 0u);
}

TEST(RangeAllocator, GrowsToFitWhatIsAskedAndAtLeastDoubles) {
    RangeAllocator allocator{};
    // From nothing: what is asked.
    EXPECT_EQ(allocator.GrowToFit(10), 10u);
    EXPECT_EQ(allocator.Allocate(10), 0u);
    // A little more: twice as much, so that the next ones fit too.
    EXPECT_EQ(allocator.GrowToFit(1), 20u);
    EXPECT_EQ(allocator.Allocate(1), 10u);
    // Much more: all of it fits after what is there, used or not.
    EXPECT_EQ(allocator.GrowToFit(100), 120u);
    EXPECT_EQ(allocator.GetFreeSize(), 109u);
    EXPECT_EQ(allocator.Allocate(109), 11u);
}
