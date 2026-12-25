#pragma once

#include "DataStructures/Plane.h"
#include "Physics/Colliders/ColliderSet.h"

#include <glm/vec3.hpp>

#include <vector>

/**
 * \brief Tells how far the colliders go during a step.
 */
class ColliderTravel {
public:
    /**
     * \brief Takes the colliders of a step, in place of the ones of another.
     * \param starts Where the colliders are when the step begins.
     * \param targets Where the same colliders are when it ends, in the same order.
     */
    void Set(const ColliderSet& starts, const ColliderSet& targets);

    /**
     * \brief Tells whether any collider moves in the step.
     * \return False when they are all still.
     */
    [[nodiscard]] bool IsAnyMoving() const;

    /**
     * \brief Finds how far the colliders go near a point.
     * \param center The point, in the space of the colliders.
     * \param radius How far from the point counts as near, in meters.
     * \return How far the one that goes the furthest does, in meters, at the most. 0 when none that moves comes near.
     */
    [[nodiscard]] float FindNear(glm::vec3 center, float radius) const;

    /**
     * \brief Finds how far the colliders go, wherever they are.
     * \return How far the one that goes the furthest does, in meters. 0 when none moves.
     */
    [[nodiscard]] float FindFurthest() const;

private:
    struct MovedPlane {
        Plane From{};
        Plane To{};
    };

    struct MovedSolid {
        // Of its center.
        glm::vec3 From{};
        glm::vec3 To{};

        // How far from its center it reaches, and how far its furthest point goes in the step.
        float BoundingRadius{};
        float Travel{};
    };

    // Only the ones that are not still.
    std::vector<MovedPlane> _planes{};

    std::vector<MovedSolid> _solids{};
};
