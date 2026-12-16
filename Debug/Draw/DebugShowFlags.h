#pragma once

// Which debug lines the engine makes, in the whole scene: the Show part of the Debug menu of the editor. Without it, none. Which
// views draw them is said by their layers (RenderLayer::DebugLines).
struct DebugShowFlags {
    // A line along each constraint, a cross on each particle that collides, a grid on each plane, the shape of each solid: made
    // by PhysicsDebugSystem, in DebugLines, but for the ones of the particles that are on the GPU, drawn from there (see ParticleLines).
    bool PhysicsLines{false};

    // The ray of every click in the viewport, for some seconds: made by PickingRaySystem of the editor.
    bool PickingRay{false};
};
