#pragma once

#include "Physics/Colliders/ColliderSet.h"

/**
 * \brief The colliders of the scene as the last update of the physics found them, relative to the origin of
 *  PhysicsSettings, for who simulates something else against them. They are valid until its next update.
 */
struct PhysicsColliders {
    /**
     * \brief Where the colliders were when the update began. One that was not there yet is where it goes.
     */
    ColliderSet Starts{};

    /**
     * \brief Where the same colliders go in the first step of the update, in the same order: where their entities are.
     */
    ColliderSet Targets{};
};
