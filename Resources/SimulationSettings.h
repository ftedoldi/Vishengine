#pragma once

#include <cstdint>

// How the simulation advances. Read by the engine at the beginning of every frame (see FrameTime), written by whoever controls the
// simulation, e.g. the play controls of the editor.
struct SimulationSettings {
    bool IsPaused{false};

    // 0.5: half speed. The steps keep their length: there are fewer of them.
    float TimeScale{1.f};

    // The length of a step of the simulation.
    float FixedStepSeconds{1.f / 60.f};

    // Steps to make while paused, one per frame, e.g. asked with the Step button of the editor. The engine counts them down; while
    // the simulation runs they are dropped.
    uint32_t PendingSteps{0};
};
