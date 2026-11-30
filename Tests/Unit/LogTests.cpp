#include "Support/LogTesting.h"

#include "Core/Log.h"

#include <gmock/gmock.h>

#include <thread>
#include <vector>

using testing::ElementsAre;
using testing::HasSubstr;
using testing::IsEmpty;

namespace {

uint64_t Revision() {
    return Log::GetEntries().Revision();
}

class LogTest : public testing::Test {
protected:
    void SetUp() override { Log::Clear(); }
    void TearDown() override { Log::Clear(); }
};

}

TEST_F(LogTest, StoresMessagesInOrderWithTheirLevel) {
    Log::Info("first");
    Log::Warning("second");
    Log::Error("third");

    const auto entries{LogTesting::Entries()};
    ASSERT_EQ(entries.size(), 3u);
    EXPECT_EQ(entries[0].Level, LogLevel::Info);
    EXPECT_EQ(entries[0].Message, "first");
    EXPECT_EQ(entries[1].Level, LogLevel::Warning);
    EXPECT_EQ(entries[1].Message, "second");
    EXPECT_EQ(entries[2].Level, LogLevel::Error);
    EXPECT_EQ(entries[2].Message, "third");
}

TEST_F(LogTest, FormatsItsArguments) {
    Log::Info("{} + {} = {:.1f}", 1, "two", 3.0);
    EXPECT_THAT(LogTesting::Messages(LogLevel::Info), ElementsAre("1 + two = 3.0"));
}

TEST_F(LogTest, WriteDoesNotInterpretTheMessage) {
    Log::Write(LogLevel::Info, "100% {not a placeholder} %s");
    EXPECT_THAT(LogTesting::Messages(LogLevel::Info), ElementsAre("100% {not a placeholder} %s"));
}

TEST_F(LogTest, CollapsesConsecutiveIdenticalMessages) {
    for (int i{0}; i < 5; ++i) {
        Log::Error("again");
    }
    const auto entries{LogTesting::Entries()};
    ASSERT_EQ(entries.size(), 1u);
    EXPECT_EQ(entries[0].RepeatCount, 5u);
}

TEST_F(LogTest, DoesNotCollapseDifferentLevelsOrInterleavedMessages) {
    Log::Info("same");
    Log::Warning("same");
    Log::Info("same");
    EXPECT_EQ(LogTesting::Entries().size(), 3u);
}

TEST_F(LogTest, TimestampsNeverGoBack) {
    Log::Info("a");
    Log::Info("b");
    const auto entries{LogTesting::Entries()};
    EXPECT_GE(entries[0].Timestamp, 0.0);
    EXPECT_GE(entries[1].Timestamp, entries[0].Timestamp);
}

TEST_F(LogTest, RevisionChangesWithEveryMessage) {
    const auto initial{Revision()};
    Log::Info("a");
    const auto afterFirst{Revision()};
    Log::Info("a");// collapsed, but the repeat count changed
    const auto afterRepeat{Revision()};
    Log::Clear();

    EXPECT_GT(afterFirst, initial);
    EXPECT_GT(afterRepeat, afterFirst);
    EXPECT_GT(Revision(), afterRepeat);
}

TEST_F(LogTest, ClearRemovesEverything) {
    Log::Info("a");
    Log::Clear();
    EXPECT_THAT(LogTesting::Entries(), IsEmpty());
}

TEST_F(LogTest, DropsTheOldestMessagesBeyondTheLimit) {
    testing::internal::CaptureStdout();
    for (int i{0}; i < 5010; ++i) {
        Log::Info("message {}", i);
    }
    testing::internal::GetCapturedStdout();

    const auto entries{LogTesting::Entries()};
    ASSERT_EQ(entries.size(), 5000u);
    EXPECT_EQ(entries.front().Message, "message 10");
    EXPECT_EQ(entries.back().Message, "message 5009");
}

TEST_F(LogTest, EchoesInfoToStdout) {
    testing::internal::CaptureStdout();
    Log::Info("hello");
    std::fflush(stdout);
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "[info] hello\n");
}

TEST_F(LogTest, EchoesProblemsToStderr) {
    testing::internal::CaptureStderr();
    Log::Warning("careful");
    Log::Error("broken");
    const auto output{testing::internal::GetCapturedStderr()};
    EXPECT_THAT(output, HasSubstr("[warning] careful\n"));
    EXPECT_THAT(output, HasSubstr("[error] broken\n"));
}

TEST_F(LogTest, CanBeUsedFromSeveralThreads) {
    constexpr int threadCount{8};
    constexpr int messagesPerThread{200};
    testing::internal::CaptureStdout();
    {
        std::vector<std::jthread> threads{};
        for (int thread{0}; thread < threadCount; ++thread) {
            threads.emplace_back([thread] {
                for (int i{0}; i < messagesPerThread; ++i) {
                    Log::Info("thread {} message {}", thread, i);
                }
            });
        }
    }
    testing::internal::GetCapturedStdout();

    uint32_t total{0};
    for (const auto& entry : LogTesting::Entries()) {
        total += entry.RepeatCount;
    }
    EXPECT_EQ(total, static_cast<uint32_t>(threadCount * messagesPerThread));
}
