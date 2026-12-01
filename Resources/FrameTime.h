#pragma once

// Resources are the singletons of the scene: they live in the registry context (registry.ctx()).

// Written at the beginning of every frame.
struct FrameTime {
    float DeltaSeconds{};
};
