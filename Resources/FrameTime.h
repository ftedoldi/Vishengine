#pragma once

#include <cstdint>

/**
 * \brief The time of the frame, written at its beginning. As every resource, there is one of it, in the context of the
 *  registry.
 */
struct FrameTime {
    /**
     * \brief The real seconds since the previous frame, at most a quarter of a second, neither paused nor slowed down.
     *  For what follows the real time, such as the camera of an editor.
     */
    float DeltaSeconds{};

    /**
     * \brief How many steps the simulation makes in this frame: none while it is paused or if the frame is short,
     *  never more than a few. What simulates counts these, not DeltaSeconds, to go the same at any frame rate.
     */
    uint32_t FixedSteps{};

    /**
     * \brief The length of each step, in seconds.
     */
    float FixedStepSeconds{};

    /**
     * \brief How far the time is beyond the last step, from 0 to 1 of a step. What is simulated is drawn that far from
     *  its state before the last step to its state after it, so that its motion is smooth.
     */
    float FixedStepAlpha{};
};
