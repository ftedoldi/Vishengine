#pragma once

#include "Coordinates/Transform.h"
#include "Core/Physics/ParticleShapes.h"
#include "Physics/Colliders/ColliderSet.h"
#include "Physics/Colliders/ColliderTravel.h"
#include "Physics/Particles/ParticleRange.h"
#include "Resources/PhysicsSettings.h"

#include <entt/entt.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief A teleport of a whole object: it turns around a point, then goes on. It meets nothing on the way.
 */
struct ObjectTeleport {
    ParticleRange Particles{};

    /**
     * \brief The point that the object turns around, in the space of the solver.
     */
    glm::vec3 Pivot{0.f};

    glm::quat Rotation{0.f, 0.f, 0.f, 1.f};

    glm::vec3 Translation{0.f};
};

/**
 * \brief Where a fixed particle goes during a step, in the space of the solver.
 */
struct FixedParticleTarget {
    uint32_t Particle{};

    glm::vec3 Position{0.f};
};

/**
 * \brief How the objects follow their entities in a step.
 */
struct ObjectMoves {
    /**
     * \brief The objects that are teleported, before the fixed particles move.
     */
    std::span<const ObjectTeleport> Teleports{};

    std::span<const FixedParticleTarget> FixedParticles{};
};

/**
 * \brief Knows which entities the objects of a solver follow, and what they need of its steps. It does not know the
 *  solver. See Docs/Physics.md.
 */
class ParticleObjects {
public:
#pragma region Objects

    /**
     * \brief Adds an object.
     * \param entity The entity that its fixed particles follow.
     * \param shape The particles that the object is made of.
     * \param particles Where they are in the solver.
     * \param world Where the entity is, in the world.
     * \param origin Where the origin of the solver is, in the world.
     */
    void Add(entt::entity entity, const ParticleShape& shape, ParticleRange particles, const Transform& world, glm::vec3 origin);

    /**
     * \brief Forgets an object.
     * \param particles Where its particles were in the solver.
     */
    void Remove(ParticleRange particles);

    /**
     * \brief Follows a change of the origin of the solver.
     * \param offset How far everything went in its space, in meters.
     */
    void Translate(glm::vec3 offset);

#pragma endregion

#pragma region Steps

    /**
     * \brief Finds in how many substeps to divide a step: more than the settings say when a collider is too fast for an
     *  object that is kept out of itself.
     * \param registry The registry of the scene.
     * \param settings How the physics simulates.
     * \param starts Where the colliders are in the solver.
     * \param targets Where the same colliders are at the end of the step.
     * \return The substeps, no more than the settings allow.
     */
    [[nodiscard]] uint32_t FindSubsteps(const entt::registry& registry, const PhysicsSettings& settings, const ColliderSet& starts, const ColliderSet& targets);

    /**
     * \brief Finds how the objects follow their entities in a step, which has to be made: the next call goes on from
     *  there. The fixed particles of an entity that is in a collider stay out of it.
     * \param registry The registry of the scene.
     * \param colliders Where the colliders are at the end of the step.
     * \param origin Where the origin of the solver is, in the world.
     * \param substeps In how many substeps the step is divided.
     * \return The motions. Valid until the next call.
     */
    [[nodiscard]] ObjectMoves FindMoves(const entt::registry& registry, const ColliderSet& colliders, glm::vec3 origin, uint32_t substeps);

#pragma endregion

private:
    // A fixed particle. LocalPosition: in the space of the entity, without its scale.
    struct FixedParticle {
        entt::entity Entity{entt::null};
        uint32_t Particle{};
        glm::vec3 LocalPosition{0.f};

        // 0 if it does not collide.
        float Radius{};
    };

    // An object kept out of itself that has fixed particles: teleported as a whole when its entity is too fast.
    struct HeldObject {
        entt::entity Entity{entt::null};
        ParticleRange Particles{};
        float SelfDistance{};

        // Of the furthest fixed particle from the entity.
        float Reach{};

        // Of the furthest particle from the entity, at rest.
        float Extent{};

        // Of the entity in the last step, in the space of the solver.
        glm::vec3 Position{0.f};
        glm::quat Rotation{0.f, 0.f, 0.f, 1.f};
    };

    // An object kept out of itself without fixed particles.
    struct FreeObject {
        uint32_t FirstParticle{};
        float SelfDistance{};
    };

    // The fixed particles of one entity. Returns how far from there they stop, out of the colliders.
    [[nodiscard]] glm::vec3 _moveFixedParticles(std::span<const FixedParticle> fixedParticles, const ColliderSet& colliders, const Transform& world, glm::vec3 origin);

    // position, rotation: of its entity now. What its particles can follow is left to the fixed particles.
    void _teleport(HeldObject& held, glm::vec3 position, glm::quat rotation, uint32_t substeps);

    // The ones of an object are one after the other.
    std::vector<FixedParticle> _fixedParticles{};

    // In the order of their fixed particles.
    std::vector<HeldObject> _held{};

    std::vector<FreeObject> _free{};

    // Kept from step to step, as the memory of what is returned.
    ColliderTravel _travel{};

    std::vector<glm::vec3> _wantedPositions{};

    std::vector<ObjectTeleport> _teleports{};

    std::vector<FixedParticleTarget> _fixedParticleTargets{};
};
