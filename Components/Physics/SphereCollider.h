#pragma once

/**
 * \brief A sphere that the particles cannot go into, around the position of its entity. It follows its entity, pushes
 *  what it meets on the way and carries what lies on it.
 */
struct SphereCollider {
    /**
     * \brief The radius of the sphere, in the space of the entity, whose scale applies.
     */
    float Radius{0.5f};
};
