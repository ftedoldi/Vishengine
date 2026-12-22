#include "FrameClock.h"

#include "Core/App/FrameConstants.h"

#include <algorithm>
#include <cmath>

namespace {

// The times of the frames are rounded: a frame exactly one step long must make one step, not none and then two.
constexpr double Tolerance{1e-6};

}

FrameTime FrameClock::Tick(const double nowSeconds, SimulationSettings& settings) {
    const auto deltaSeconds{_lastSeconds ? std::clamp(nowSeconds - *_lastSeconds, 0.0, VE::Frame::MaxDeltaSeconds) : 0.0};
    _lastSeconds = nowSeconds;

    FrameTime frameTime{.DeltaSeconds = static_cast<float>(deltaSeconds), .FixedStepSeconds = settings.FixedStepSeconds};
    const double stepSeconds{settings.FixedStepSeconds};
    if (!(stepSeconds > 0.0)) {
        return frameTime;
    }

    if (settings.IsPaused) {
        // A step asked by hand: the time of the frames still does not count.
        if (settings.PendingSteps > 0) {
            --settings.PendingSteps;
            frameTime.FixedSteps = 1;
        }
    } else {
        settings.PendingSteps = 0;
        _accumulatedSeconds += deltaSeconds * std::max(static_cast<double>(settings.TimeScale), 0.0);
        const auto steps{std::floor((_accumulatedSeconds + Tolerance) / stepSeconds)};
        _accumulatedSeconds = std::max(_accumulatedSeconds - steps * stepSeconds, 0.0);
        // What is left is less than a step: beyond the limit, the missing steps are dropped with the time they stood for. Kept, they
        // would ask for more steps in every frame, each making the frame longer (the "spiral of death").
        frameTime.FixedSteps = static_cast<uint32_t>(std::min(steps, static_cast<double>(VE::Frame::MaxStepsPerFrame)));
    }
    frameTime.FixedStepAlpha = static_cast<float>(std::clamp(_accumulatedSeconds / stepSeconds, 0.0, 1.0));
    return frameTime;
}
