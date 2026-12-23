#include "Threading/ThreadPool.h"
#include "Threading/ThreadUtils.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <mutex>
#include <ranges>
#include <thread>
#include <utility>
#include <vector>

namespace {

using Chunks = std::vector<std::pair<std::size_t, std::size_t>>;

// In the order they are done.
Chunks FindChunks(ThreadPool* const threadPool, const std::size_t count) {
    std::mutex mutex{};
    Chunks chunks{};
    VE::ThreadUtils::ForEachChunk(threadPool, count, 10, [&](const std::size_t begin, const std::size_t end) {
        const std::lock_guard lock{mutex};
        chunks.emplace_back(begin, end);
    });
    return chunks;
}

}

TEST(ThreadUtils, WithoutAPoolTheChunksAreDoneInOrder) {
    EXPECT_EQ(FindChunks(nullptr, 25), (Chunks{{0, 10}, {10, 20}, {20, 25}}));
    EXPECT_EQ(FindChunks(nullptr, 20), (Chunks{{0, 10}, {10, 20}}));
    EXPECT_TRUE(FindChunks(nullptr, 0).empty());
}

TEST(ThreadUtils, WithoutAPoolTheLoopStaysInTheCallingThread) {
    VE::ThreadUtils::ForEachChunk(nullptr, 100, 10, [id = std::this_thread::get_id()](std::size_t, std::size_t) { EXPECT_EQ(std::this_thread::get_id(), id); });
}

TEST(ThreadUtils, TheOutputsAreInTheOrderOfTheChunks) {
    ThreadPool pool{8};
    std::vector<std::vector<std::size_t>> outputs{};
    // The last loop is shorter: it gives only its own outputs, and the others keep their memory.
    for (const std::size_t count : {1000, 0, 25}) {
        for (ThreadPool* const threadPool : {&pool, static_cast<ThreadPool*>(nullptr)}) {
            std::vector<std::size_t> joined{};
            const auto chunks{VE::ThreadUtils::CollectFromChunks(threadPool, count, 10, outputs, [](const std::size_t begin, const std::size_t end, std::vector<std::size_t>& output) {
                output.clear();
                for (auto i{begin}; i < end; ++i) {
                    output.push_back(i);
                }
            })};
            EXPECT_EQ(chunks.size(), (count + 9) / 10);
            for (const auto& chunk : chunks) {
                joined.insert(joined.end(), chunk.begin(), chunk.end());
            }
            EXPECT_EQ(joined, std::views::iota(0uz, count) | std::ranges::to<std::vector>());
        }
    }
    EXPECT_EQ(outputs.size(), 100u);
}

TEST(ThreadUtils, TheChunksDoNotDependOnTheThreads) {
    for (const std::size_t threadCount : {1, 2, 8}) {
        ThreadPool pool{threadCount};
        for (const std::size_t count : {0, 1, 10, 11, 1234}) {
            auto chunks{FindChunks(&pool, count)};
            std::ranges::sort(chunks);
            EXPECT_EQ(chunks, FindChunks(nullptr, count)) << count << " elements, " << threadCount << " threads";
        }
    }
}
