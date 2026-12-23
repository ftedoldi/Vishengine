#include "Threading/ThreadPool.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <mutex>
#include <numeric>
#include <set>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

class ThreadPoolTest : public testing::TestWithParam<std::size_t> {
protected:
    ThreadPool Pool{GetParam()};
};

INSTANTIATE_TEST_SUITE_P(Threads, ThreadPoolTest, testing::Values<std::size_t>(0, 1, 2, 4, 16));

TEST_P(ThreadPoolTest, CountsTheCallingThread) {
    EXPECT_EQ(Pool.GetThreadCount(), GetParam() == 0 ? 1 : GetParam());
}

TEST_P(ThreadPoolTest, EveryElementIsVisitedOnce) {
    for (const std::size_t count : {0, 1, 2, 9, 10, 11, 1000, 12345}) {
        std::vector<std::atomic<int>> visits(count);
        Pool.ParallelFor(count, 10, [&visits](const std::size_t begin, const std::size_t end) {
            for (auto i{begin}; i < end; ++i) {
                ++visits[i];
            }
        });
        for (std::size_t i{0}; i < count; ++i) {
            ASSERT_EQ(visits[i], 1) << i << " of " << count;
        }
    }
}

TEST_P(ThreadPoolTest, ChunksHaveTheRequestedSize) {
    std::mutex mutex{};
    std::set<std::pair<std::size_t, std::size_t>> chunks{};
    Pool.ParallelFor(25, 10, [&](const std::size_t begin, const std::size_t end) {
        const std::lock_guard lock{mutex};
        chunks.emplace(begin, end);
    });
    EXPECT_EQ(chunks, (std::set<std::pair<std::size_t, std::size_t>>{{0, 10}, {10, 20}, {20, 25}}));
}

TEST_P(ThreadPoolTest, ASingleChunkRunsInTheCallingThread) {
    std::thread::id id{};
    Pool.ParallelFor(10, 10, [&id](std::size_t, std::size_t) { id = std::this_thread::get_id(); });
    EXPECT_EQ(id, std::this_thread::get_id());
}

TEST_P(ThreadPoolTest, WhatTheLoopWritesIsVisibleAfterwards) {
    // Many short loops in a row: the workers are often late, and must not touch a loop that is over.
    std::vector<int> values(64);
    for (int repetition{0}; repetition < 5000; ++repetition) {
        Pool.ParallelFor(values.size(), 4, [&values, repetition](const std::size_t begin, const std::size_t end) {
            for (auto i{begin}; i < end; ++i) {
                values[i] = repetition + static_cast<int>(i);
            }
        });
        ASSERT_EQ(std::accumulate(values.begin(), values.end(), 0), repetition * 64 + 63 * 64 / 2);
    }
}

TEST_P(ThreadPoolTest, LoopsCanBeNested) {
    std::atomic<int> sum{0};
    Pool.ParallelFor(20, 1, [this, &sum](const std::size_t begin, std::size_t) {
        Pool.ParallelFor(100, 10, [&sum, begin](const std::size_t first, const std::size_t last) { sum += static_cast<int>(begin * (last - first)); });
    });
    EXPECT_EQ(sum, 19 * 20 / 2 * 100);
}

TEST_P(ThreadPoolTest, LoopsCanBeStartedFromSeveralThreads) {
    std::atomic<int> sum{0};
    {
        std::vector<std::jthread> threads{};
        for (int i{0}; i < 4; ++i) {
            threads.emplace_back([this, &sum] {
                for (int repetition{0}; repetition < 200; ++repetition) {
                    Pool.ParallelFor(100, 7, [&sum](const std::size_t begin, const std::size_t end) { sum += static_cast<int>(end - begin); });
                }
            });
        }
    }
    EXPECT_EQ(sum, 4 * 200 * 100);
}

TEST_P(ThreadPoolTest, ExceptionsReachTheCaller) {
    for (int repetition{0}; repetition < 50; ++repetition) {
        EXPECT_THROW(Pool.ParallelFor(100, 1, [](const std::size_t begin, std::size_t) {
            if (begin == 30) {
                throw std::runtime_error{"test"};
            }
        }), std::runtime_error);
    }
    // It still works.
    std::atomic<int> count{0};
    Pool.ParallelFor(100, 1, [&count](std::size_t, std::size_t) { ++count; });
    EXPECT_EQ(count, 100);
}

namespace {

// Each chunk waits until the others have started: it only ends soon if they run in different threads.
std::size_t CountThreads(ThreadPool& pool, const int chunkCount) {
    std::mutex mutex{};
    std::set<std::thread::id> ids{};
    std::atomic<int> started{0};
    pool.ParallelFor(static_cast<std::size_t>(chunkCount), 1, [&](std::size_t, std::size_t) {
        {
            const std::lock_guard lock{mutex};
            ids.insert(std::this_thread::get_id());
        }
        ++started;
        const auto deadline{std::chrono::steady_clock::now() + std::chrono::seconds{5}};
        while (started < chunkCount && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::yield();
        }
    });
    return ids.size();
}

}

TEST(ThreadPool, TheWorkIsSharedAmongTheThreads) {
    ThreadPool pool{3};
    EXPECT_EQ(CountThreads(pool, 3), 3u);
    EXPECT_EQ(CountThreads(pool, 3), 3u) << "also after the first loop";
}

TEST(ThreadPool, SleepingWorkersWakeUp) {
    ThreadPool pool{4};
    for (int i{0}; i < 3; ++i) {
        // Much longer than the time spent waiting for the next loop before sleeping.
        std::this_thread::sleep_for(std::chrono::milliseconds{50});
        EXPECT_EQ(CountThreads(pool, 4), 4u);
    }
}

TEST(ThreadPool, TheWorkIsSharedAfterAnException) {
    ThreadPool pool{3};
    EXPECT_THROW(pool.ParallelFor(10, 1, [](std::size_t, std::size_t) { throw std::runtime_error{"test"}; }), std::runtime_error);
    EXPECT_EQ(CountThreads(pool, 3), 3u);
}

TEST(ThreadPool, AnExceptionSkipsTheChunksNotStarted) {
    ThreadPool pool{2};
    std::atomic<int> count{0};
    EXPECT_THROW(pool.ParallelFor(1000, 1, [&count](const std::size_t begin, std::size_t) {
        ++count;
        if (begin == 0) {
            throw std::runtime_error{"test"};
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }), std::runtime_error);
    EXPECT_LT(count, 900);
}

TEST(ThreadPool, CanBeDestroyedAtAnyTime) {
    for (int i{0}; i < 100; ++i) {
        ThreadPool pool{4};
        if (i % 2 == 0) {
            std::atomic<int> count{0};
            pool.ParallelFor(16, 1, [&count](std::size_t, std::size_t) { ++count; });
            EXPECT_EQ(count, 16);
        }
    }
}

TEST(ThreadPool, TheDefaultThreadCountIsReasonable) {
    EXPECT_GE(ThreadPool::GetDefaultThreadCount(), 1u);
    EXPECT_LE(ThreadPool::GetDefaultThreadCount(), 8u);
}
