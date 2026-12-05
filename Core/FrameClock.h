#pragma once

#include "Resources/FrameTime.h"
#include "Resources/SimulationSettings.h"

#include <cstdint>
#include <optional>

// Turns the real time of the frames into fixed steps of simulation: the real time goes into an accumulator, from which every whole step
// is taken; what is left waits for the next frame. Its limits are in FrameConstants.h.
// The time is given, not read: the engine gives the time of the clock of the window, the tests whatever they need.
class FrameClock {
public:
    // Advances to nowSeconds: the time of the frame that begins. The first time, nothing has passed yet.
    // Takes one of the SimulationSettings::PendingSteps, if paused.
    [[nodiscard]] FrameTime Tick(double nowSeconds, SimulationSettings& settings);

private:
    // Double precision: as a float, the absolute time is too coarse to measure a frame after some hours.
    std::optional<double> _lastSeconds{};

    // Simulation time not yet made into steps.
    double _accumulatedSeconds{0.0};
};
