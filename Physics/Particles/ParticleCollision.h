#pragma once

/**
 * \brief How the particles of an object collide: each is a sphere.
 */
struct ParticleCollision {
    /**
     * \brief The radius of each particle, in meters, 0 for particles that do not collide.
     */
    float Radius{0.f};

    /**
     * \brief Whether the particles of the object collide with each other: the ones of a block of marbles do, the ones
     *  of a rope do not.
     */
    bool WithEachOther{false};

    /**
     * \brief How far apart the ones that are not next to each other at rest are kept, in meters, so that a cloth does
     *  not go through itself. 0 if they are not, as it has to be with WithEachOther. See Docs/Physics.md.
     */
    float SelfDistance{0.f};

    /**
     * \brief Tells whether particles can collide so.
     * \return Whether no size is negative, and not both WithEachOther and SelfDistance are asked for.
     */
    [[nodiscard]] constexpr bool IsValid() const;
};

constexpr bool ParticleCollision::IsValid() const {
    return Radius >= 0.f && SelfDistance >= 0.f && !(WithEachOther && SelfDistance > 0.f);
}
