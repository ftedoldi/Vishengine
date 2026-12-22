#pragma once

/**
 * \brief A capsule that the particles cannot go into: a cylinder along the Y of its entity, with a half sphere at each
 *  end. It follows its entity, pushes what it meets and carries what lies on it.
 */
struct CapsuleCollider {
    /**
     * \brief The radius of the cylinder and of its ends, in the space of the entity, whose scale applies.
     */
    float Radius{0.25f};

    /**
     * \brief Half the length of the cylinder, without the round ends, in the space of the entity, whose scale applies.
     */
    float HalfHeight{0.5f};
};
