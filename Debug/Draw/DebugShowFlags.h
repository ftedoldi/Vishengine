#pragma once

/**
 * \brief Which debug lines are made, in the whole scene. The views that show them have the layer for it.
 */
struct DebugShowFlags {
    /**
     * \brief Whether the physics is shown: a line along each constraint, a cross on each particle that collides, a grid
     *  on each plane, the outline of each solid.
     */
    bool PhysicsLines{false};

    /**
     * \brief Whether the ray of every click in the viewport is shown, for some seconds.
     */
    bool PickingRay{false};
};
