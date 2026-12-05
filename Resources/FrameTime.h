#pragma once

#include <cstdint>

// Resources are the singletons of the scene: they live in the registry context (registry.ctx()).

// Written at the beginning of every frame, by the FrameClock of the engine.
struct FrameTime {
    // Real seconds since the previous frame, at most a quarter of a second: for what follows the real time, e.g. the camera of the
    // editor or how long a debug line lasts. Neither paused nor slowed down by SimulationSettings.
    float DeltaSeconds{};

    // How many steps the simulation (e.g. the physics) makes in this frame, each FixedStepSeconds long. None while paused, or when the
    // frame is shorter than a step; never more than a few, even after a long frame. The simulation uses these, never DeltaSeconds: the
    // same simulated time is always the same steps, whatever the frame rate.
    uint32_t FixedSteps{};

    float FixedStepSeconds{};

    // How far the real time is beyond the last step, as a fraction of a step, from 0 to 1: to draw the simulation between its last two
    // states, so that the motion is smooth when the frames and the steps do not line up.
    float FixedStepAlpha{};
};
