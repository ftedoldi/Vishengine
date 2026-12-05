#pragma once

#include "Components/Physics/ParticleBody.h"
#include "AssetStores/Handle.h"
#include "Coordinates/Transform.h"
#include "DataStructures/Plane.h"
#include "Physics/MovingSolids.h"
#include "Physics/ParticleSolver.h"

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

// Simulates the objects made of particles (Rope, Cloth, LooseParticles) in the fixed steps of FrameTime, against the planes of the
// PlaneColliders and the solids of the SphereColliders, BoxColliders, CapsuleColliders and MeshColliders: the particles are not entities, the objects are, and their
// ParticleBody says where their particles are. It runs before TransformSystem, so it reads where the entities are with
// TransformUtils::ComputeWorldTransform().
// The fixed particles of an object (the end of a rope, the pins of a cloth) are its anchors: they follow its entity.
// A step is divided into the substeps of PhysicsSettings, or into more when a collider goes faster than an object that is kept
// out of itself can follow: see _findSubsteps().
// Two solvers, which do the same, as the physics engines of games do: the one on the CPU, which the system keeps, for most objects,
// the ones that the game reads, and few; and the one on the GPU, when the system is given one, for the objects whose description
// asks for it (IsOnGpu): many particles that the game does not read, as debris or a heap of sand. An object that asks for the GPU
// when there is none is on the CPU. All the colliders stop the particles of both, but the particles of one solver do not touch the
// ones of the other. The particles of the GPU stay there: ClothShapes says in which buffers the ones of the cloths are, and
// ParticleLines in which ones their debug lines are drawn from. Nothing is read back.
// A class for the solver, and for the bodies to free: collected when a ParticleBody goes (a registry binding, see RegistryBindings:
// bookkeeping only), freed in the next update.
// An object is made from its description once. When the description is replaced (PhysicsFactory, registry.replace() or patch(),
// not by writing into the component, which nothing sees), it is made again from the new one, as it is made the first time: where
// its entity is, at rest. When the description is removed, its particles go. Both in the next update, from other bindings.
// reads: Rope, Cloth, LooseParticles, PlaneCollider, SphereCollider, BoxCollider, CapsuleCollider, MeshCollider, MeshNode, Mesh, RelativeTransform, Relationship,
//        FrameTime (resource), PhysicsSettings (resource)
// writes: ParticleBody, ClothShapes (resource), DebugLines (resource), ParticleLines (resource)
class PhysicsSystem {
public:
    // gpuSolver: may be null. It must outlive the system, and only the system adds to it.
    // meshes: where the triangles of the MeshColliders are read from; may be null, and they then stop nothing. It must outlive
    // the system.
    explicit PhysicsSystem(entt::registry& registry, GpuParticleSolver* gpuSolver = nullptr, const MeshStore* meshes = nullptr);

    ~PhysicsSystem();

    PhysicsSystem(const PhysicsSystem&) = delete("connected to the signals of the registry by its address");

    PhysicsSystem& operator=(const PhysicsSystem&) = delete("connected to the signals of the registry by its address");

    PhysicsSystem(PhysicsSystem&&) = delete("connected to the signals of the registry by its address");

    PhysicsSystem& operator=(PhysicsSystem&&) = delete("connected to the signals of the registry by its address");

    void Update(entt::registry& registry);

    // The one on the CPU: the objects that are not on the GPU. Read only: for the tests and the tools.
    [[nodiscard]] const ParticleSolver& GetSolver() const;

private:
    // A fixed particle of an object, which follows its entity: where it is in the space of the entity, without its scale. Written when
    // the object is made, so that changing its description afterwards moves nothing.
    struct Anchor {
        entt::entity Entity{entt::null};
        uint32_t Particle{};
        glm::vec3 LocalPosition{};

        // Of the particles of its object: 0 for the ones that do not collide.
        float Radius{};
    };

    // An object that is kept out of itself (ParticleCollision::SelfDistance) and has anchors. Its particles go no faster than
    // VE::Particle::SelfTravelShare allows, so they cannot follow anchors that go faster: pulled by them all the same, the object
    // goes through itself, and stays knotted. What its entity does beyond what they can follow carries the object as a whole
    // instead (see _moveAnchors).
    struct HeldBody {
        entt::entity Entity{entt::null};
        ParticleRange Particles{};
        float SelfDistance{};

        // How far from its entity its furthest anchor is.
        float Reach{};

        // How far from its entity its furthest particle is, when it is at rest.
        float Extent{};

        // Where its entity was in the last step, in the space of the solvers: or as near as its anchors could be.
        glm::vec3 Position{};
        glm::quat Rotation{};
    };

    // An object that is kept out of itself and has no anchors.
    struct FreeBody {
        uint32_t FirstParticle{};
        float SelfDistance{};
    };

    // What the system remembers of the objects of one of its solvers.
    struct Bodies {
        // The ones of an object are one after the other.
        std::vector<Anchor> Anchors{};

        // In the order of their anchors.

        std::vector<HeldBody> Held{};

        // The objects that are kept out of themselves and have no anchors: nothing says where they are, the ones of the GPU are
        // not read back.
        std::vector<FreeBody> Free{};

        // Of the entities destroyed since the last update.
        std::vector<ParticleBody> Destroyed{};
    };

    // What is drawn of the particles of one solver.
    struct DrawnParticles {
        std::span<const glm::vec3> Positions{};
        std::span<const glm::vec3> PreviousPositions{};
        std::span<const float> Radii{};
        std::span<const DistanceConstraint> Constraints{};
    };

#pragma region Registry signals

    void _onBodyDestroyed(entt::registry& registry, entt::entity entity);

    // A Rope, a Cloth or LooseParticles was replaced, or removed: remembered until the next update.
    void _onDescriptionChanged(entt::registry& registry, entt::entity entity);

#pragma endregion

#pragma region Bodies

    void _makeRopes(entt::registry& registry);

    void _makeCloths(entt::registry& registry);

    void _makeLooseParticles(entt::registry& registry);

    // Adds the particles and the constraints of an object to one of the solvers, and its ParticleBody to entity. positions: in the
    // space of the entity, which is at world; the fixed ones (inverse mass 0) become its anchors. The constraints refer to the
    // particles by their index in positions. The object goes to the solver on the GPU when isOnGpu and there is one, else to the
    // one on the CPU.
    void _addBody(entt::registry& registry, entt::entity entity, const Transform& world, std::span<const glm::vec3> positions,
                  std::span<const float> inverseMasses, ParticleCollision collision, std::span<const DistanceConstraint> constraints, bool isOnGpu);

    // solverPositions: the same positions, in the space of the solvers. Returns where the particles are in the solver.
    template<typename Solver>
    ParticleRange _addBodyTo(Solver& solver, Bodies& bodies, bool isOnGpu, entt::registry& registry, entt::entity entity, const Transform& world,
                             std::span<const glm::vec3> positions, std::span<const glm::vec3> solverPositions, std::span<const float> inverseMasses,
                             ParticleCollision collision, std::span<const DistanceConstraint> constraints);

    // Frees the particles and the constraints of the destroyed entities.
    template<typename Solver>
    void _freeDestroyed(Solver& solver, Bodies& bodies);

#pragma endregion

#pragma region Colliders

    // The planes go where their entities are, during the next step: what they meet on the way gets their motion.
    void _placePlanes(const entt::registry& registry);

    // The same for the spheres and the boxes, which also carry what lies on them.
    void _placeSolids(const entt::registry& registry);

    // The triangles of a mesh that a MeshCollider uses, or null when the mesh is not there: read from the store and put in a tree
    // the first time, which waits for the GPU, and kept.
    [[nodiscard]] const TriangleBvh* _findShape(Handle<MeshAsset> mesh);

#pragma endregion

#pragma region Steps

    // Before a step: the anchors go where their entities are, during it.
    // But not into a collider, for an object that collides: its anchors are fixed particles, which nothing stops, while the rest
    // of it is stopped, and what links them would pull it through the collider, all of it to one place (measured: a cloth whose
    // entity went a meter under the floor and back went through itself 237 times, and stayed knotted). They stop where the
    // nearest of them is out of it, all moved by the same, as if their entity was there: see _findWayOut(). So the anchors of
    // an entity that is in a collider are not where it is, until it comes out.
    // And the objects that are kept out of themselves are carried as a whole by what their entities did since the last step,
    // beyond what their particles can follow: their anchors are then left with that to do. An entity that jumps (moved while the
    // simulation is paused, or all at once) takes its object with it, as it is; one that is dragged fast leaves it the pull of
    // a slower drag. As the cloths of the engines do, with a different measure: NvCloth and Unreal let the cloth feel a share of
    // the motion of its frame (inertia scale, velocity scale) and none of what is beyond a threshold (teleport); here the limit
    // is what the particles are allowed to do.
    template<typename Solver>
    void _moveAnchors(const entt::registry& registry, Solver& solver, Bodies& bodies, uint32_t substeps);

    // In how many substeps the next step is divided: the ones of the settings, or more when a collider goes further in it than
    // the particles of an object that is kept out of itself may, which go no further than VE::Particle::SelfTravelShare of
    // their SelfDistance in a substep. Such a collider pushes them further than that, through the rest of their object, which
    // stays knotted on it (measured: see ClothThroughItselfPushed in GpuPhysicsSystemTests). With enough substeps that it goes
    // no further than they may in each, they get out of its way; up to PhysicsSettings::MaxSubsteps, beyond which it is
    // faster than what is paid for.
    // Only the colliders that come near the object count, where it may be: within what it is long of its entity, for the ones
    // with anchors. The others may be anywhere: every collider counts.
    // How far the collider goes, not how far from the object: a collider that moves with the entity of an object that is carried
    // (see _moveAnchors) counts as much as one that comes at it.
    [[nodiscard]] uint32_t _findSubsteps(const entt::registry& registry, const PhysicsSettings& settings);

    // How far to move points, in the space of the solvers, so that none of them is nearer than radius to the inside of a plane
    // or of a solid: as they are when this step ends.
    [[nodiscard]] glm::vec3 _findWayOut(std::span<const glm::vec3> points, float radius) const;

#pragma endregion

#pragma region Drawing

    // Where the particles of the cloths are drawn, for who draws them: see ClothShapes. particles: the ones of the solver on the CPU.
    void _writeClothShapes(entt::registry& registry, const DrawnParticles& particles, float alpha) const;

    // The lines of the particles of the solver on the CPU, of the planes and of the solids.
    void _drawDebugLines(entt::registry& registry, const DrawnParticles& particles, float alpha) const;

    // Where who draws the lines of the particles of the solver on the GPU finds them: see ParticleLines. Nothing to draw, when
    // they are not wanted.
    void _writeParticleLines(entt::registry& registry, bool areDrawn, float alpha) const;

#pragma endregion

    entt::registry& _registry;

    // The entities whose description changed, or went, since the last update.
    std::vector<entt::entity> _changed{};

    ParticleSolver _solver{};

    Bodies _bodies{};

    // Where the particles of the solver on the CPU were before the last step. What is drawn is between there and where they are (see
    // FrameTime::FixedStepAlpha), so that the motion is smooth when the frames and the steps do not line up. The solver on the GPU
    // keeps the ones of its particles there.
    std::vector<glm::vec3> _previousPositions{};

    // Null when the system was not given one.
    GpuParticleSolver* _gpuSolver{};

    // Null when the system was not given one.
    const MeshStore* _meshes{};

    // The trees of the meshes of the MeshColliders. Each at an address that does not change, which the solvers keep; never
    // removed: a mesh that is gone leaves its tree here.
    struct MeshShape {
        Handle<MeshAsset> Mesh{};
        std::unique_ptr<TriangleBvh> Triangles{};
    };

    std::vector<MeshShape> _shapes{};

    Bodies _gpuBodies{};

    // Where the origin of the solvers is, in the world.
    glm::vec3 _origin{0.f};

    // In the space of the solvers, with the PlaneCollider each comes from. Kept from frame to frame to avoid allocations, as the scratch
    // memory of the bodies made.
    std::vector<Plane> _planes{};

    std::vector<entt::entity> _planeEntities{};

    std::vector<entt::entity> _foundPlaneEntities{};

    std::vector<Plane> _planeStarts{};

    // A solid of the solvers: the collider of an entity, which may have one of each kind. Part: which of the meshes of its entity,
    // for a MeshCollider.
    struct SolidOwner {
        entt::entity Entity{entt::null};
        SolidKind Kind{};
        uint32_t Part{};

        [[nodiscard]] bool operator==(const SolidOwner&) const = default;
    };

    // The same for the solids: where their colliders are, in the space of the solvers, and whose each is.
    std::vector<Solid> _solids{};

    std::vector<SolidOwner> _solidOwners{};

    std::vector<SolidOwner> _foundSolidOwners{};

    std::vector<Solid> _solidStarts{};

    // The colliders that move in a step, while its substeps are counted: see _findSubsteps().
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

    // Where the anchors of an object are going, while they are moved.
    std::vector<glm::vec3> _anchorTargets{};

    std::vector<glm::vec3> _bodyPositions{};

    std::vector<float> _bodyInverseMasses{};

    std::vector<DistanceConstraint> _bodyConstraints{};
};
