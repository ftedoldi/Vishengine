#pragma once

#include <cstdint>

/**
 * \brief How the simulation advances. It is read at the beginning of every frame.
 */
struct SimulationSettings {
    bool IsPaused{false};

    /**
     * \brief How fast the simulation goes: 1 follows the real time, 0.5 goes at half the speed. The steps keep their
     *  length, and there are fewer of them.
     */
    float TimeScale{1.f};

    /**
     * \brief The length of a step of the simulation, in seconds.
     */
    float FixedStepSeconds{1.f / 60.f};

    /**
     * \brief The steps to make while the simulation is paused, one in each frame. The engine counts them down, and
     *  drops them while the simulation runs.
     */
    uint32_t PendingSteps{0};
};
