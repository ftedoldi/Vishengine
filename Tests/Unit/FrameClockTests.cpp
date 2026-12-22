#include "Core/App/FrameClock.h"
#include "Core/App/FrameConstants.h"
#include "Resources/FrameTime.h"
#include "Resources/SimulationSettings.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <random>
#include <vector>

namespace {

constexpr double Step{1.0 / 60.0};

class FrameClockTest : public testing::Test {
protected:
    // A frame that lasts deltaSeconds after the previous one.
    FrameTime Frame(const double deltaSeconds) {
        Now += deltaSeconds;
        return Clock.Tick(Now, Settings);
    }

    // The steps made by frames of these lengths.
    uint32_t StepsOf(const std::vector<double>& deltas) {
        uint32_t steps{0};
        for (const auto delta : deltas) {
            steps += Frame(delta).FixedSteps;
        }
        return steps;
    }

    FrameClock Clock{};
    SimulationSettings Settings{};
    // Not from zero: the clock of the window starts when the program does.
    double Now{12.5};
};

}

TEST_F(FrameClockTest, NothingHasPassedAtTheFirstFrame) {
    const auto frame{Clock.Tick(Now, Settings)};
    EXPECT_EQ(frame.DeltaSeconds, 0.f);
    EXPECT_EQ(frame.FixedSteps, 0u);
    EXPECT_FLOAT_EQ(frame.FixedStepSeconds, Settings.FixedStepSeconds);
}

TEST_F(FrameClockTest, AFrameAsLongAsAStepMakesOneStep) {
    static_cast<void>(Frame(0.0));
    for (int i{0}; i < 600; ++i) {
        ASSERT_EQ(Frame(Step).FixedSteps, 1u) << "frame " << i << ": the rounding of the times must not give none and then two";
    }
}

TEST_F(FrameClockTest, WhatIsLeftWaitsForTheNextFrame) {
    static_cast<void>(Frame(0.0));
    // 10 ms: less than a step.
    auto frame{Frame(0.010)};
    EXPECT_EQ(frame.FixedSteps, 0u);
    EXPECT_NEAR(frame.FixedStepAlpha, 0.6f, 1e-4f);
    // 20 ms in all: a step, and 3.3 ms left.
    frame = Frame(0.010);
    EXPECT_EQ(frame.FixedSteps, 1u);
    EXPECT_NEAR(frame.FixedStepAlpha, 0.2f, 1e-4f);
    // A slow frame: 43.3 ms, two steps, and 10 ms left.
    frame = Frame(0.040);
    EXPECT_EQ(frame.FixedSteps, 2u);
    EXPECT_NEAR(frame.FixedStepAlpha, 0.6f, 1e-4f);
    EXPECT_FLOAT_EQ(frame.DeltaSeconds, 0.040f);
}

TEST_F(FrameClockTest, TheSameTimeIsTheSameStepsWhateverTheFrameRate) {
    static_cast<void>(Frame(0.0));
    std::mt19937 random{7};
    std::uniform_real_distribution<double> delta{0.001, 0.05};
    std::vector<double> deltas{};
    double total{0.0};
    while (total < 10.0) {
        deltas.push_back(delta(random));
        total += deltas.back();
    }
    const auto steps{StepsOf(deltas)};
    EXPECT_NEAR(static_cast<double>(steps) * Step, total, Step);
}

TEST_F(FrameClockTest, ALongFrameCountsAsAQuarterOfASecond) {
    static_cast<void>(Frame(0.0));
    const auto frame{Frame(5.0)};
    EXPECT_FLOAT_EQ(frame.DeltaSeconds, static_cast<float>(VE::Frame::MaxDeltaSeconds));
}

TEST_F(FrameClockTest, ASimulationThatCannotKeepUpSlowsDown) {
    static_cast<void>(Frame(0.0));
    // 15 steps would be needed.
    EXPECT_EQ(Frame(0.25).FixedSteps, VE::Frame::MaxStepsPerFrame);
    // The missing ones are not asked for later.
    EXPECT_EQ(Frame(Step).FixedSteps, 1u);
}

TEST_F(FrameClockTest, TheTimeDoesNotGoBack) {
    static_cast<void>(Frame(0.0));
    const auto frame{Frame(-1.0)};
    EXPECT_EQ(frame.DeltaSeconds, 0.f);
    EXPECT_EQ(frame.FixedSteps, 0u);
}

TEST_F(FrameClockTest, WhilePausedThereAreNoStepsButTheRealTimeGoesOn) {
    static_cast<void>(Frame(0.0));
    static_cast<void>(Frame(0.010));
    Settings.IsPaused = true;
    for (int i{0}; i < 100; ++i) {
        const auto frame{Frame(Step)};
        ASSERT_EQ(frame.FixedSteps, 0u);
        EXPECT_NEAR(frame.DeltaSeconds, Step, 1e-6);
        EXPECT_NEAR(frame.FixedStepAlpha, 0.6f, 1e-4f) << "the drawing stays where the simulation stopped";
    }
    // Resumed: no burst of steps for the paused time.
    Settings.IsPaused = false;
    EXPECT_EQ(Frame(0.010).FixedSteps, 1u);
}

TEST_F(FrameClockTest, AtHalfSpeedThereAreHalfTheSteps) {
    Settings.TimeScale = 0.5f;
    static_cast<void>(Frame(0.0));
    EXPECT_EQ(StepsOf(std::vector<double>(120, Step)), 60u);
}

TEST_F(FrameClockTest, StepsOfAnotherLength) {
    Settings.FixedStepSeconds = 1.f / 120.f;
    static_cast<void>(Frame(0.0));
    const auto frame{Frame(Step)};
    EXPECT_EQ(frame.FixedSteps, 2u);
    EXPECT_FLOAT_EQ(frame.FixedStepSeconds, 1.f / 120.f);
}

TEST_F(FrameClockTest, WithoutAStepLengthThereAreNoSteps) {
    Settings.FixedStepSeconds = 0.f;
    static_cast<void>(Frame(0.0));
    EXPECT_EQ(Frame(0.1).FixedSteps, 0u);
}

TEST_F(FrameClockTest, StaysAccurateAfterRunningForADay) {
    Now = 24.0 * 60.0 * 60.0;
    static_cast<void>(Frame(0.0));
    EXPECT_NEAR(Frame(0.0166).DeltaSeconds, 0.0166f, 1e-6f);
}

TEST_F(FrameClockTest, WhilePausedTheStepsAskedAreMadeOnePerFrame) {
    Settings.IsPaused = true;
    static_cast<void>(Frame(0.0));
    Settings.PendingSteps = 2;
    EXPECT_EQ(Frame(Step).FixedSteps, 1u);
    EXPECT_EQ(Frame(Step).FixedSteps, 1u);
    EXPECT_EQ(Frame(Step).FixedSteps, 0u);
    EXPECT_EQ(Settings.PendingSteps, 0u);
}

TEST_F(FrameClockTest, WhileRunningTheStepsAskedAreDropped) {
    static_cast<void>(Frame(0.0));
    Settings.PendingSteps = 3;
    EXPECT_EQ(Frame(0.001).FixedSteps, 0u);
    EXPECT_EQ(Settings.PendingSteps, 0u) << "not made later, when paused";
}
