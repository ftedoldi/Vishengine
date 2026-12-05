#pragma once

#include "Components/Physics/ParticleBody.h"
#include "AssetStores/Handle.h"
#include "Coordinates/Transform.h"
#include "DataStructures/Plane.h"
#include "Physics/Colliders/MovingSolids.h"
#include "Physics/Particles/ParticleSolver.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

class GpuParticleSolver;
class MeshStore;
class TriangleBvh;
struct MeshAsset;
struct PhysicsSettings;

// Simulates Rope, Cloth and LooseParticles in fixed steps, against the colliders. Objects are on the CPU solver, or on the GPU
// one when they ask for it (IsOnGpu). Runs before TransformSystem. See Docs/Physics.md.
// reads: Rope, Cloth, LooseParticles, PlaneCollider, SphereCollider, BoxCollider, CapsuleCollider, MeshCollider, MeshNode, Mesh, RelativeTransform, Relationship,
//        FrameTime (resource), PhysicsSettings (resource)
// writes: ParticleBody, ClothShapes (resource), DebugLines (resource), ParticleLines (resource)
class PhysicsSystem {
public:
    // gpuSolver and meshes may be null, and must outlive the system. Only the system adds to gpuSolver.
    explicit PhysicsSystem(entt::registry& registry, GpuParticleSolver* gpuSolver = nullptr, const MeshStore* meshes = nullptr);

    ~PhysicsSystem();

    PhysicsSystem(const PhysicsSystem&) = delete("connected to the signals of the registry by its address");

    PhysicsSystem& operator=(const PhysicsSystem&) = delete("connected to the signals of the registry by its address");

    PhysicsSystem(PhysicsSystem&&) = delete("connected to the signals of the registry by its address");

    PhysicsSystem& operator=(PhysicsSystem&&) = delete("connected to the signals of the registry by its address");

    void Update(entt::registry& registry);

    // The CPU one. For the tests and the tools.
    [[nodiscard]] const ParticleSolver& GetSolver() const;

private:
    // A fixed particle that follows its entity. LocalPosition: in the space of the entity, without its scale.
    struct Anchor {
        entt::entity Entity{entt::null};
        uint32_t Particle{};
        glm::vec3 LocalPosition{};

        // 0 if it does not collide.
        float Radius{};
    };

    // An object kept out of itself that has anchors: carried as a whole when its entity is too fast (see _moveAnchors).
    struct HeldBody {
        entt::entity Entity{entt::null};
        ParticleRange Particles{};
        float SelfDistance{};

        // Of the furthest anchor from the entity.
        float Reach{};

        // Of the furthest particle from the entity, at rest.
        float Extent{};

        // Of the entity in the last step, in the space of the solvers.
        glm::vec3 Position{};
        glm::quat Rotation{};
    };

    // An object kept out of itself without anchors.
    struct FreeBody {
        uint32_t FirstParticle{};
        float SelfDistance{};
    };

    // The objects of one solver.
    struct Bodies {
        // The ones of an object are one after the other.
        std::vector<Anchor> Anchors{};

        // In the order of their anchors.

        std::vector<HeldBody> Held{};

        std::vector<FreeBody> Free{};

        // Since the last update.
        std::vector<ParticleBody> Destroyed{};
    };

    struct DrawnParticles {
        std::span<const glm::vec3> Positions{};
        std::span<const glm::vec3> PreviousPositions{};
        std::span<const float> Radii{};
        std::span<const DistanceConstraint> Constraints{};
    };

#pragma region Registry signals

    void _onBodyDestroyed(entt::registry& registry, entt::entity entity);

    // Replaced or removed: handled in the next update.
    void _onDescriptionChanged(entt::registry& registry, entt::entity entity);

#pragma endregion

#pragma region Bodies

    void _makeRopes(entt::registry& registry);

    void _makeCloths(entt::registry& registry);

    void _makeLooseParticles(entt::registry& registry);

    // positions: in the space of the entity; the fixed ones become its anchors. The constraints index positions.
    void _addBody(entt::registry& registry, entt::entity entity, const Transform& world, std::span<const glm::vec3> positions,
                  std::span<const float> inverseMasses, ParticleCollision collision, std::span<const DistanceConstraint> constraints, bool isOnGpu);

    // solverPositions: the same positions, in the space of the solvers.
    template<typename Solver>
    ParticleRange _addBodyTo(Solver& solver, Bodies& bodies, bool isOnGpu, entt::registry& registry, entt::entity entity, const Transform& world,
                             std::span<const glm::vec3> positions, std::span<const glm::vec3> solverPositions, std::span<const float> inverseMasses,
                             ParticleCollision collision, std::span<const DistanceConstraint> constraints);

    template<typename Solver>
    void _freeDestroyed(Solver& solver, Bodies& bodies);

#pragma endregion

#pragma region Colliders

    void _placePlanes(const entt::registry& registry);

    void _placeSolids(const entt::registry& registry);

    // Null when the mesh is not there.
    [[nodiscard]] const TriangleBvh* _findShape(Handle<MeshAsset> mesh);

#pragma endregion

#pragma region Steps

    // The anchors go where their entities are, but not into a collider; held objects are carried. See Docs/Physics.md.
    template<typename Solver>
    void _moveAnchors(const entt::registry& registry, Solver& solver, Bodies& bodies, uint32_t substeps);

    // More than the settings say when a collider is too fast for an object kept out of itself. See Docs/Physics.md.
    [[nodiscard]] uint32_t _findSubsteps(const entt::registry& registry, const PhysicsSettings& settings);

    // How far to move points so that none is nearer than radius to a collider, as they are at the end of this step.
    [[nodiscard]] glm::vec3 _findWayOut(std::span<const glm::vec3> points, float radius) const;

#pragma endregion

#pragma region Drawing

    // particles: the ones of the CPU solver.
    void _writeClothShapes(entt::registry& registry, const DrawnParticles& particles, float alpha) const;

    void _drawDebugLines(entt::registry& registry, const DrawnParticles& particles, float alpha) const;

    void _writeParticleLines(entt::registry& registry, bool areDrawn, float alpha) const;

#pragma endregion

    entt::registry& _registry;

    // The entities whose description changed, or went, since the last update.
    std::vector<entt::entity> _changed{};

    ParticleSolver _solver{};

    Bodies _bodies{};

    // Of the CPU solver, before the last step: what is drawn is between these and the current ones.
    std::vector<glm::vec3> _previousPositions{};

    GpuParticleSolver* _gpuSolver{};

    const MeshStore* _meshes{};

    // Never removed: the solvers keep their addresses.
    struct MeshShape {
        Handle<MeshAsset> Mesh{};
        std::unique_ptr<TriangleBvh> Triangles{};
    };

    std::vector<MeshShape> _shapes{};

    Bodies _gpuBodies{};

    // In the world.
    glm::vec3 _origin{0.f};

    // In the space of the solvers. Kept from frame to frame, as the scratch memory below.
    std::vector<Plane> _planes{};

    std::vector<entt::entity> _planeEntities{};

    std::vector<entt::entity> _foundPlaneEntities{};

    std::vector<Plane> _planeStarts{};

    // An entity may have a collider of each kind. Part: which mesh of the entity, for a MeshCollider.
    struct SolidOwner {
        entt::entity Entity{entt::null};
        SolidKind Kind{};
        uint32_t Part{};

        [[nodiscard]] bool operator==(const SolidOwner&) const = default;
    };

    std::vector<Solid> _solids{};

    std::vector<SolidOwner> _solidOwners{};

    std::vector<SolidOwner> _foundSolidOwners{};

    std::vector<Solid> _solidStarts{};

    // For _findSubsteps().
    struct MovedPlane {
        Plane From{};
        Plane To{};
    };

    struct MovedSolid {
        // Of its center.
        glm::vec3 From{};
        glm::vec3 To{};

        // How far from its center it reaches, and how far its furthest point goes in the step.
        float Reach{};
        float Travel{};
    };

    std::vector<MovedPlane> _movedPlanes{};

    std::vector<MovedSolid> _movedSolids{};

    std::vector<glm::vec3> _anchorTargets{};

    std::vector<glm::vec3> _bodyPositions{};

    std::vector<float> _bodyInverseMasses{};

    std::vector<DistanceConstraint> _bodyConstraints{};
};
