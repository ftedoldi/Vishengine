#pragma once

#include "Resources/FrameTime.h"
#include "Resources/SimulationSettings.h"

#include <cstdint>
#include <optional>

// Turns the real time of the frames into fixed steps of simulation: the real time goes into an accumulator, from which every whole step
// is taken; what is left waits for the next frame.
// The time is given, not read: the engine gives the time of the clock of the window, the tests whatever they need.
class FrameClock {
public:
    // A longer frame, e.g. after a breakpoint or while a window is dragged, counts as this long.
    static constexpr double MaxDeltaSeconds{0.25};

    // If the simulation cannot keep up, the time beyond these steps is dropped: it slows down, instead of asking for more and more
    // steps in every frame, each making the frame longer (the "spiral of death").
    static constexpr uint32_t MaxStepsPerFrame{8};

    // Advances to nowSeconds: the time of the frame that begins. The first time, nothing has passed yet.
    // Takes one of the SimulationSettings::PendingSteps, if paused.
    [[nodiscard]] FrameTime Tick(double nowSeconds, SimulationSettings& settings);

private:
    // Double precision: as a float, the absolute time is too coarse to measure a frame after some hours.
    std::optional<double> _lastSeconds{};

    // Simulation time not yet made into steps.
    double _accumulatedSeconds{0.0};
};
