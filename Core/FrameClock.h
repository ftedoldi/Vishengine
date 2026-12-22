#pragma once

#include "Resources/FrameTime.h"
#include "Resources/SimulationSettings.h"

#include <cstdint>
#include <optional>

/**
 * \brief Turns the real time of the frames into fixed steps of simulation. What is less than a step waits for the next
 *  frame.
 */
class FrameClock {
public:
    /**
     * \brief Begins a frame. In the first one no time has passed.
     * \param nowSeconds The time at which the frame begins, in seconds, of a clock that is always the same.
     * \param settings How the simulation advances. While it is paused one of its pending steps is made, while it runs
     *  they are dropped.
     * \return How much time has passed, and how many steps the simulation makes.
     */
    [[nodiscard]] FrameTime Tick(double nowSeconds, SimulationSettings& settings);

private:
    // Double precision: as a float, the absolute time is too coarse to measure a frame after some hours.
    std::optional<double> _lastSeconds{};

    // Simulation time not yet made into steps.
    double _accumulatedSeconds{0.0};
};
