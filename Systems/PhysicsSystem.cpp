#include "PhysicsSystem.h"

#include "Components/Physics/BoxCollider.h"
#include "Components/Physics/CapsuleCollider.h"
#include "Components/Physics/Cloth.h"
#include "AssetStores/MeshStore.h"
#include "Components/Mesh.h"
#include "Components/MeshNode.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/MeshCollider.h"
#include "Components/Physics/PlaneCollider.h"
#include "Components/Physics/Rope.h"
#include "Components/Physics/SphereCollider.h"
#include "Core/TransformUtils.h"
#include "Math/Geometry.h"
#include "Physics/Gpu/GpuParticleSolver.h"
#include "Physics/Particles/ParticleConstants.h"
#include "Physics/Colliders/TriangleBvh.h"
#include "Resources/ClothShapes.h"
#include "Resources/DebugLines.h"
#include "Resources/FrameTime.h"
#include "Resources/ParticleLines.h"
#include "Resources/PhysicsSettings.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <variant>

namespace {

constexpr glm::vec3 ConstraintColor{1.f, 0.6f, 0.1f};

constexpr glm::vec3 ParticleColor{0.3f, 0.8f, 1.f};

constexpr glm::vec3 PlaneColor{0.5f, 0.5f, 0.6f};

// The grid drawn on a plane: lines this far apart, as many on each side of its entity.
constexpr float PlaneGridSpacing{1.f};

constexpr int PlaneGridHalfLines{5};

// The sides of the circles drawn around a sphere.
constexpr int SphereCircleSides{24};

// Of what its particles may go in a step: the rest of what the entity did carries the object as a whole.
constexpr float HeldTravelShare{0.25f};

// Out of one collider, an anchor may be in another; and how far in it may be left, which is rounding.
constexpr int WayOutRounds{4};
constexpr float WayOutSlack{1e-6f};

// How much further from its anchors than at rest a particle may be.
constexpr float HeldStretch{1.25f};

// The angle that a rotation turns by, in radians: the short way around.
float FindAngle(const glm::quat from, const glm::quat to) {
    const auto turn{to * glm::conjugate(from)};
    return 2.f * std::asin(std::min(glm::length(glm::vec3{turn.x, turn.y, turn.z}), 1.f));
}

bool IsValid(const Rope& rope) { return rope.Segments > 0 && rope.Length > 0.f && rope.Mass > 0.f && rope.Radius >= 0.f; }

bool IsValid(const Cloth& cloth) {
    return cloth.Segments.x > 0 && cloth.Segments.y > 0 && cloth.Size.x > 0.f && cloth.Size.y > 0.f && cloth.Mass > 0.f && cloth.Radius >= 0.f &&
           cloth.StretchCompliance >= 0.f && cloth.ShearCompliance >= 0.f && cloth.BendCompliance >= 0.f;
}

bool IsValid(const LooseParticles& particles) {
    return particles.Counts.x > 0 && particles.Counts.y > 0 && particles.Counts.z > 0 && particles.Radius > 0.f && particles.Mass > 0.f;
}

#pragma region Solids

void ScaleShape(SolidSphere& sphere, const float scale) {
    sphere.Radius *= scale;
}

void ScaleShape(SolidBox& box, const float scale) {
    box.HalfExtents *= scale;
}

void ScaleShape(SolidCapsule& capsule, const float scale) {
    capsule.Radius *= scale;
    capsule.HalfLength *= scale;
}

void ScaleShape(SolidMesh& mesh, const float scale) {
    mesh.Scale *= scale;
}

// A solid of this shape where an entity is, as large as it, in the space of the solvers.
Solid PlaceSolid(SolidShape shape, const Transform& world, const glm::vec3 origin) {
    std::visit([&](auto& kind) { ScaleShape(kind, world.Scale); }, shape);
    return {.Shape = shape, .Position = world.Position - origin, .Rotation = world.Rotation};
}

#pragma endregion

#pragma region Drawing the solids

std::array<glm::vec3, 3> FindAxes(const glm::quat rotation) {
    return {rotation * glm::vec3{1.f, 0.f, 0.f}, rotation * glm::vec3{0.f, 1.f, 0.f}, rotation * glm::vec3{0.f, 0.f, 1.f}};
}

// A corner of the circle around center in the plane of first and second, of SphereCircleSides corners.
glm::vec3 FindCircleCorner(const glm::vec3 center, const float radius, const glm::vec3 first, const glm::vec3 second, const int corner) {
    const auto angle{glm::two_pi<float>() * static_cast<float>(corner) / static_cast<float>(SphereCircleSides)};
    return center + radius * (std::cos(angle) * first + std::sin(angle) * second);
}

// Three circles, one around each axis.
void DrawShape(DebugLines& lines, const Solid& solid, const glm::vec3 center, const SolidSphere& sphere) {
    const auto axes{FindAxes(solid.Rotation)};
    for (auto axis{0uz}; axis < 3; ++axis) {
        const auto first{axes[(axis + 1) % 3]};
        const auto second{axes[(axis + 2) % 3]};
        for (int side{0}; side < SphereCircleSides; ++side) {
            lines.Add(FindCircleCorner(center, sphere.Radius, first, second, side), FindCircleCorner(center, sphere.Radius, first, second, side + 1), PlaneColor);
        }
    }
}

// Its twelve edges.
void DrawShape(DebugLines& lines, const Solid& solid, const glm::vec3 center, const SolidBox& box) {
    const auto axes{FindAxes(solid.Rotation)};
    for (auto axis{0uz}; axis < 3; ++axis) {
        // The four along this axis.
        const auto along{axes[axis] * box.HalfExtents[static_cast<glm::length_t>(axis)]};
        const auto first{axes[(axis + 1) % 3] * box.HalfExtents[static_cast<glm::length_t>((axis + 1) % 3)]};
        const auto second{axes[(axis + 2) % 3] * box.HalfExtents[static_cast<glm::length_t>((axis + 2) % 3)]};
        for (const auto firstSide : {-1.f, 1.f}) {
            for (const auto secondSide : {-1.f, 1.f}) {
                const auto corner{center + first * firstSide + second * secondSide};
                lines.Add(corner - along, corner + along, PlaneColor);
            }
        }
    }
}

// A circle at each end, four lines between them, and two half circles over each end.
void DrawShape(DebugLines& lines, const Solid& solid, const glm::vec3 center, const SolidCapsule& capsule) {
    const auto axes{FindAxes(solid.Rotation)};
    for (const auto end : {-1.f, 1.f}) {
        const auto endCenter{center + axes[1] * (end * capsule.HalfLength)};
        for (int side{0}; side < SphereCircleSides; ++side) {
            lines.Add(FindCircleCorner(endCenter, capsule.Radius, axes[0], axes[2], side), FindCircleCorner(endCenter, capsule.Radius, axes[0], axes[2], side + 1),
                      PlaneColor);
        }
        // Across its X and across its Z.
        for (const auto across : {axes[0], axes[2]}) {
            for (int side{0}; side < SphereCircleSides / 2; ++side) {
                lines.Add(FindCircleCorner(endCenter, capsule.Radius, across, axes[1] * end, side),
                          FindCircleCorner(endCenter, capsule.Radius, across, axes[1] * end, side + 1), PlaneColor);
            }
        }
    }
    const auto along{axes[1] * capsule.HalfLength};
    for (const auto side : {axes[0], -axes[0], axes[2], -axes[2]}) {
        lines.Add(center + side * capsule.Radius - along, center + side * capsule.Radius + along, PlaneColor);
    }
}

// The edges of the box of its triangles, in its space: as large as it is, where it is.
void DrawShape(DebugLines& lines, const Solid& solid, const glm::vec3 center, const SolidMesh& mesh) {
    if (!mesh.Triangles) {
        return;
    }
    const auto corner{[&](const glm::vec3 which) {
        return center + solid.Rotation * (glm::mix(mesh.Triangles->GetLower(), mesh.Triangles->GetUpper(), which) * mesh.Scale);
    }};
    for (auto axis{0uz}; axis < 3; ++axis) {
        // The four along this axis.
        for (const auto first : {0.f, 1.f}) {
            for (const auto second : {0.f, 1.f}) {
                glm::vec3 from{0.f};
                from[static_cast<glm::length_t>((axis + 1) % 3)] = first;
                from[static_cast<glm::length_t>((axis + 2) % 3)] = second;
                auto to{from};
                to[static_cast<glm::length_t>(axis)] = 1.f;
                lines.Add(corner(from), corner(to), PlaneColor);
            }
        }
    }
}

#pragma endregion

}

// A fixed particle that follows its entity. LocalPosition: in the space of the entity, without its scale.
struct PhysicsSystem::Anchor {
    entt::entity Entity{entt::null};
    uint32_t Particle{};
    glm::vec3 LocalPosition{};

    // 0 if it does not collide.
    float Radius{};
};

// An object kept out of itself that has anchors: carried as a whole when its entity is too fast (see _moveAnchors).
struct PhysicsSystem::HeldBody {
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
struct PhysicsSystem::FreeBody {
    uint32_t FirstParticle{};
    float SelfDistance{};
};

struct PhysicsSystem::DrawnParticles {
    std::span<const glm::vec3> Positions{};
    std::span<const glm::vec3> PreviousPositions{};
    std::span<const float> Radii{};
    std::span<const DistanceConstraint> Constraints{};
};

struct PhysicsSystem::MeshShape {
    Handle<MeshAsset> Mesh{};
    std::unique_ptr<TriangleBvh> Triangles{};
};

// An entity may have a collider of each kind. Part: which mesh of the entity, for a MeshCollider.
struct PhysicsSystem::SolidOwner {
    entt::entity Entity{entt::null};
    // Its place in SolidShape.
    std::size_t Kind{};
    uint32_t Part{};

    [[nodiscard]] bool operator==(const SolidOwner&) const = default;
};

// For _findSubsteps().
struct PhysicsSystem::MovedPlane {
    Plane From{};
    Plane To{};
};

struct PhysicsSystem::MovedSolid {
    // Of its center.
    glm::vec3 From{};
    glm::vec3 To{};

    // How far from its center it reaches, and how far its furthest point goes in the step.
    float Reach{};
    float Travel{};
};

PhysicsSystem::PhysicsSystem(entt::registry& registry, GpuParticleSolver* const gpuSolver, const MeshStore* const meshes)
    : _registry{registry}, _gpuSolver{gpuSolver}, _meshes{meshes} {
    _registry.on_destroy<ParticleBody>().connect<&PhysicsSystem::_onBodyDestroyed>(this);
    _registry.on_update<Rope>().connect<&PhysicsSystem::_onDescriptionChanged>(this);
    _registry.on_destroy<Rope>().connect<&PhysicsSystem::_onDescriptionChanged>(this);
    _registry.on_update<Cloth>().connect<&PhysicsSystem::_onDescriptionChanged>(this);
    _registry.on_destroy<Cloth>().connect<&PhysicsSystem::_onDescriptionChanged>(this);
    _registry.on_update<LooseParticles>().connect<&PhysicsSystem::_onDescriptionChanged>(this);
    _registry.on_destroy<LooseParticles>().connect<&PhysicsSystem::_onDescriptionChanged>(this);
}

PhysicsSystem::~PhysicsSystem() {
    _registry.on_destroy<ParticleBody>().disconnect(this);
    _registry.on_update<Rope>().disconnect(this);
    _registry.on_destroy<Rope>().disconnect(this);
    _registry.on_update<Cloth>().disconnect(this);
    _registry.on_destroy<Cloth>().disconnect(this);
    _registry.on_update<LooseParticles>().disconnect(this);
    _registry.on_destroy<LooseParticles>().disconnect(this);
}

void PhysicsSystem::Update(entt::registry& registry) {
    const auto* const frameTime{registry.ctx().find<const FrameTime>()};
    const auto* const foundSettings{registry.ctx().find<const PhysicsSettings>()};
    const auto settings{foundSettings ? *foundSettings : PhysicsSettings{}};
    ParticleSolverSettings solverSettings{.Gravity = settings.Gravity,
                                          .Substeps = settings.Substeps,
                                          .Restitution = settings.Restitution,
                                          .Friction = settings.Friction};
    _solver.SetSettings(solverSettings);
    if (_gpuSolver) {
        _gpuSolver->SetSettings(solverSettings);
    }

    // A new origin: the particles stay where they are in the world.
    if (settings.Origin != _origin) {
        const auto offset{_origin - settings.Origin};
        _solver.Translate(offset);
        if (_gpuSolver) {
            _gpuSolver->Translate(offset);
        }
        for (auto& position : _previousPositions) {
            position += offset;
        }
        for (auto* const bodies : {&_bodies, &_gpuBodies}) {
            for (auto& held : bodies->Held) {
                held.Position += offset;
            }
        }
        _origin = settings.Origin;
    }

    // Their particles are no longer what the description says. Made again below, if it still has one.
    for (const auto entity : _changed) {
        if (registry.valid(entity)) {
            registry.remove<ParticleBody>(entity);
        }
    }
    _changed.clear();

    _freeDestroyed(_solver, _bodies);
    if (_gpuSolver) {
        _freeDestroyed(*_gpuSolver, _gpuBodies);
    }

    _makeRopes(registry);
    _makeCloths(registry);
    _makeLooseParticles(registry);
    _placePlanes(registry);
    _placeSolids(registry);

    const auto steps{frameTime ? frameTime->FixedSteps : 0u};
    for (uint32_t step{0}; step < steps; ++step) {
        // Before the CPU step, which says where the colliders are.
        solverSettings.Substeps = _findSubsteps(registry, settings);
        _solver.SetSettings(solverSettings);
        // Before the previous positions are kept: what is carried is not seen on its way.
        _moveAnchors(registry, _solver, _bodies, solverSettings.Substeps);
        if (step + 1 == steps) {
            std::ranges::copy(_solver.GetPositions(), _previousPositions.begin());
        }
        _solver.Step(frameTime->FixedStepSeconds);
        if (_gpuSolver) {
            _gpuSolver->SetSettings(solverSettings);
            _moveAnchors(registry, *_gpuSolver, _gpuBodies, solverSettings.Substeps);
            _gpuSolver->Step(frameTime->FixedStepSeconds);
        }
    }

    const auto alpha{frameTime ? frameTime->FixedStepAlpha : 1.f};
    const DrawnParticles particles{.Positions = _solver.GetPositions(),
                                   .PreviousPositions = _previousPositions,
                                   .Radii = _solver.GetRadii(),
                                   .Constraints = _solver.GetDistanceConstraints()};
    _writeClothShapes(registry, particles, alpha);
    if (settings.DrawDebugLines) {
        _drawDebugLines(registry, particles, alpha);
    }
    _writeParticleLines(registry, settings.DrawDebugLines, alpha);
}

const ParticleSolver& PhysicsSystem::GetSolver() const {
    return _solver;
}

#pragma region Registry signals

void PhysicsSystem::_onBodyDestroyed(entt::registry& registry, const entt::entity entity) {
    const auto& body{registry.get<const ParticleBody>(entity)};
    (body.IsOnGpu ? _gpuBodies : _bodies).Destroyed.push_back(body);
}

void PhysicsSystem::_onDescriptionChanged(entt::registry&, const entt::entity entity) {
    _changed.push_back(entity);
}

#pragma endregion

#pragma region Bodies

void PhysicsSystem::_makeRopes(entt::registry& registry) {
    for (const auto entity : registry.view<const Rope>(entt::exclude<ParticleBody>)) {
        const auto& rope{registry.get<const Rope>(entity)};
        if (!IsValid(rope) || !registry.all_of<RelativeTransform>(entity)) {
            continue;
        }
        const auto segmentLength{rope.Length / static_cast<float>(rope.Segments)};

        _bodyPositions.clear();
        _bodyInverseMasses.clear();
        _bodyConstraints.clear();
        for (uint32_t i{0}; i <= rope.Segments; ++i) {
            _bodyPositions.emplace_back(segmentLength * static_cast<float>(i), 0.f, 0.f);
            // The first one hangs from the entity; the mass is shared by the others.
            _bodyInverseMasses.push_back(i == 0 ? 0.f : static_cast<float>(rope.Segments) / rope.Mass);
            if (i > 0) {
                _bodyConstraints.push_back({.First = i - 1, .Second = i, .RestLength = segmentLength, .Compliance = rope.Compliance});
            }
        }
        // Its segments overlap: SelfDistance instead of colliding with itself. See Docs/Physics.md.
        _addBody(registry, entity, TransformUtils::ComputeWorldTransform(registry, entity), _bodyPositions, _bodyInverseMasses,
                 {.Radius = rope.Radius, .WithEachOther = false, .SelfDistance = rope.CollidesWithItself ? segmentLength : 0.f}, _bodyConstraints,
                 rope.IsOnGpu);
    }
}

void PhysicsSystem::_makeCloths(entt::registry& registry) {
    for (const auto entity : registry.view<const Cloth>(entt::exclude<ParticleBody>)) {
        const auto& cloth{registry.get<const Cloth>(entity)};
        if (!IsValid(cloth) || !registry.all_of<RelativeTransform>(entity)) {
            continue;
        }
        // A grid of particles, row after row: the first row is the edge at the entity.
        const auto columns{cloth.Segments.x + 1};
        const auto rows{cloth.Segments.y + 1};
        const auto spacing{cloth.Size / glm::vec2{cloth.Segments}};
        const auto particleAt{[columns](const uint32_t column, const uint32_t row) { return row * columns + column; }};

        _bodyPositions.clear();
        _bodyInverseMasses.clear();
        // The mass is shared by all the particles: what the fixed ones weigh is held by their pins.
        const auto inverseMass{static_cast<float>(columns * rows) / cloth.Mass};
        for (uint32_t row{0}; row < rows; ++row) {
            for (uint32_t column{0}; column < columns; ++column) {
                _bodyPositions.emplace_back((static_cast<float>(column) - static_cast<float>(cloth.Segments.x) * 0.5f) * spacing.x, 0.f,
                                            static_cast<float>(row) * spacing.y);
                const auto isCorner{column == 0 || column == cloth.Segments.x};
                const auto isPinned{row == 0 && (cloth.Pins == ClothPins::Edge || (cloth.Pins == ClothPins::Corners && isCorner))};
                _bodyInverseMasses.push_back(isPinned ? 0.f : inverseMass);
            }
        }

        _bodyConstraints.clear();
        const auto link{[&](const uint32_t first, const uint32_t second, const float compliance) {
            _bodyConstraints.push_back({.First = first,
                                        .Second = second,
                                        .RestLength = glm::distance(_bodyPositions[first], _bodyPositions[second]),
                                        .Compliance = compliance});
        }};
        for (uint32_t row{0}; row < rows; ++row) {
            for (uint32_t column{0}; column < columns; ++column) {
                const auto hasNextColumn{column + 1 < columns};
                const auto hasNextRow{row + 1 < rows};
                // Threads.
                if (hasNextColumn) {
                    link(particleAt(column, row), particleAt(column + 1, row), cloth.StretchCompliance);
                }
                if (hasNextRow) {
                    link(particleAt(column, row), particleAt(column, row + 1), cloth.StretchCompliance);
                }
                // Shear.
                if (hasNextColumn && hasNextRow) {
                    link(particleAt(column, row), particleAt(column + 1, row + 1), cloth.ShearCompliance);
                    link(particleAt(column + 1, row), particleAt(column, row + 1), cloth.ShearCompliance);
                }
                // Bending.
                if (column + 2 < columns) {
                    link(particleAt(column, row), particleAt(column + 2, row), cloth.BendCompliance);
                }
                if (row + 2 < rows) {
                    link(particleAt(column, row), particleAt(column, row + 2), cloth.BendCompliance);
                }
            }
        }
        // SelfDistance instead of colliding with itself. See Docs/Physics.md.
        _addBody(registry, entity, TransformUtils::ComputeWorldTransform(registry, entity), _bodyPositions, _bodyInverseMasses,
                 {.Radius = cloth.Radius, .WithEachOther = false, .SelfDistance = cloth.CollidesWithItself ? std::min(spacing.x, spacing.y) : 0.f},
                 _bodyConstraints, cloth.IsOnGpu);
    }
}

void PhysicsSystem::_makeLooseParticles(entt::registry& registry) {
    for (const auto entity : registry.view<const LooseParticles>(entt::exclude<ParticleBody>)) {
        const auto& loose{registry.get<const LooseParticles>(entity)};
        if (!IsValid(loose) || !registry.all_of<RelativeTransform>(entity)) {
            continue;
        }
        // A little apart, so that they do not start in contact.
        const auto spacing{2.2f * loose.Radius};
        const auto center{(glm::vec3{loose.Counts} - 1.f) * 0.5f};

        _bodyPositions.clear();
        for (uint32_t x{0}; x < loose.Counts.x; ++x) {
            for (uint32_t y{0}; y < loose.Counts.y; ++y) {
                for (uint32_t z{0}; z < loose.Counts.z; ++z) {
                    _bodyPositions.push_back((glm::vec3{x, y, z} - center) * spacing);
                }
            }
        }
        _bodyInverseMasses.assign(_bodyPositions.size(), 1.f / loose.Mass);
        _addBody(registry, entity, TransformUtils::ComputeWorldTransform(registry, entity), _bodyPositions, _bodyInverseMasses,
                 {.Radius = loose.Radius, .WithEachOther = true}, {}, loose.IsOnGpu);
    }
}

void PhysicsSystem::_addBody(entt::registry& registry, const entt::entity entity, const Transform& world, const std::span<const glm::vec3> positions,
                             const std::span<const float> inverseMasses, const ParticleCollision collision,
                             const std::span<const DistanceConstraint> constraints, const bool isOnGpu) {
    // Without the scale: the sizes of an object are in meters.
    std::vector<glm::vec3> solverPositions(positions.size());
    std::ranges::transform(positions, solverPositions.begin(),
                           [&](const glm::vec3 position) { return world.Position + world.Rotation * position - _origin; });

    // Its particles touch only the ones of the objects in the same solver.
    if (isOnGpu && _gpuSolver) {
        static_cast<void>(_addBodyTo(*_gpuSolver, _gpuBodies, true, registry, entity, world, positions, solverPositions, inverseMasses, collision, constraints));
        return;
    }
    const auto particles{_addBodyTo(_solver, _bodies, false, registry, entity, world, positions, solverPositions, inverseMasses, collision, constraints)};
    // Nothing before: it is drawn where it is.
    _previousPositions.resize(_solver.GetParticleCount());
    std::ranges::copy(solverPositions, _previousPositions.begin() + particles.First);
}

template<typename Solver>
ParticleRange PhysicsSystem::_addBodyTo(Solver& solver, Bodies& bodies, const bool isOnGpu, entt::registry& registry, const entt::entity entity,
                                        const Transform& world, const std::span<const glm::vec3> positions, const std::span<const glm::vec3> solverPositions,
                                        const std::span<const float> inverseMasses, const ParticleCollision collision,
                                        const std::span<const DistanceConstraint> constraints) {
    const auto particles{solver.AddParticles(solverPositions, inverseMasses, collision)};
    auto reach{0.f};
    auto extent{0.f};
    auto hasAnchors{false};
    for (uint32_t i{0}; i < particles.Count; ++i) {
        extent = std::max(extent, glm::length(positions[i]));
        // An assigned 0, never a computed one.
        if (inverseMasses[i] == 0.f) {
            bodies.Anchors.push_back({.Entity = entity, .Particle = particles.First + i, .LocalPosition = positions[i], .Radius = collision.Radius});
            reach = std::max(reach, glm::length(positions[i]));
            hasAnchors = true;
        }
    }
    if (hasAnchors && collision.SelfDistance > 0.f) {
        bodies.Held.push_back({.Entity = entity,
                               .Particles = particles,
                               .SelfDistance = collision.SelfDistance,
                               .Reach = reach,
                               .Extent = extent,
                               .Position = world.Position - _origin,
                               .Rotation = world.Rotation});
    } else if (collision.SelfDistance > 0.f) {
        bodies.Free.push_back({.FirstParticle = particles.First, .SelfDistance = collision.SelfDistance});
    }

    std::vector<DistanceConstraint> solverConstraints(constraints.begin(), constraints.end());
    for (auto& constraint : solverConstraints) {
        constraint.First += particles.First;
        constraint.Second += particles.First;
    }
    registry.emplace<ParticleBody>(entity, particles, solver.AddDistanceConstraints(solverConstraints), isOnGpu);
    return particles;
}

template<typename Solver>
void PhysicsSystem::_freeDestroyed(Solver& solver, Bodies& bodies) {
    for (const auto& body : bodies.Destroyed) {
        const auto particles{body.Particles};
        solver.RemoveDistanceConstraints(body.Constraints);
        solver.RemoveParticles(particles);
        // Before their places are given to the particles of another object, which nothing holds.
        std::erase_if(bodies.Anchors, [&](const Anchor& anchor) {
            return anchor.Particle >= particles.First && anchor.Particle < particles.First + particles.Count;
        });
        std::erase_if(bodies.Held, [&](const HeldBody& held) { return held.Particles.First == particles.First; });
        std::erase_if(bodies.Free, [&](const FreeBody& free) { return free.FirstParticle == particles.First; });
    }
    bodies.Destroyed.clear();
}

#pragma endregion

#pragma region Colliders

void PhysicsSystem::_placePlanes(const entt::registry& registry) {
    _planes.clear();
    _foundPlaneEntities.clear();
    for (const auto entity : registry.view<const PlaneCollider, const RelativeTransform>()) {
        const auto world{TransformUtils::ComputeWorldTransform(registry, entity)};
        const auto normal{glm::normalize(world.Rotation * glm::vec3{0.f, 1.f, 0.f})};
        _planes.push_back({.Normal = normal, .Distance = -glm::dot(normal, world.Position - _origin)});
        _foundPlaneEntities.push_back(entity);
    }

    // Other colliders than before: the old ones go on from where they are. Both solvers get the same.
    if (_foundPlaneEntities != _planeEntities) {
        const auto planesBefore{_solver.GetPlanes()};
        _planeStarts.clear();
        for (auto i{0uz}; i < _planes.size(); ++i) {
            const auto before{std::ranges::find(_planeEntities, _foundPlaneEntities[i])};
            _planeStarts.push_back(before != _planeEntities.end() ? planesBefore[before - _planeEntities.begin()] : _planes[i]);
        }
        _solver.SetPlanes(_planeStarts);
        if (_gpuSolver) {
            _gpuSolver->SetPlanes(_planeStarts);
        }
        std::swap(_planeEntities, _foundPlaneEntities);
    }
    for (uint32_t plane{0}; plane < _planes.size(); ++plane) {
        _solver.MovePlane(plane, _planes[plane]);
        if (_gpuSolver) {
            _gpuSolver->MovePlane(plane, _planes[plane]);
        }
    }
}

void PhysicsSystem::_placeSolids(const entt::registry& registry) {
    _solids.clear();
    _foundSolidOwners.clear();
    const auto add{[&](const entt::entity entity, const SolidShape& shape) {
        _solids.push_back(PlaceSolid(shape, TransformUtils::ComputeWorldTransform(registry, entity), _origin));
        _foundSolidOwners.push_back({.Entity = entity, .Kind = shape.index()});
    }};
    for (const auto [entity, sphere, _] : registry.view<const SphereCollider, const RelativeTransform>().each()) {
        add(entity, SolidSphere{.Radius = sphere.Radius});
    }
    for (const auto [entity, box, _] : registry.view<const BoxCollider, const RelativeTransform>().each()) {
        add(entity, SolidBox{.HalfExtents = box.HalfSize});
    }
    for (const auto [entity, capsule, _] : registry.view<const CapsuleCollider, const RelativeTransform>().each()) {
        add(entity, SolidCapsule{.Radius = capsule.Radius, .HalfLength = capsule.HalfHeight});
    }
    // A solid for each mesh of a node that has a MeshCollider: its triangles, where the node is and as large as it is.
    for (const auto [entity, node, _] : registry.view<const MeshCollider, const MeshNode, const RelativeTransform>().each()) {
        const auto world{TransformUtils::ComputeWorldTransform(registry, entity)};
        for (uint32_t part{0}; part < node.Meshes.size(); ++part) {
            const auto* const mesh{registry.valid(node.Meshes[part]) ? registry.try_get<const Mesh>(node.Meshes[part]) : nullptr};
            if (const auto* const shape{mesh ? _findShape(mesh->Value) : nullptr}) {
                _solids.push_back(PlaceSolid(SolidMesh{.Triangles = shape}, world, _origin));
                _foundSolidOwners.push_back({.Entity = entity, .Kind = _solids.back().Shape.index(), .Part = part});
            }
        }
    }

    // As the planes: other colliders than before, and the ones that were there go on from where their solids are.
    if (_foundSolidOwners != _solidOwners) {
        const auto solidsBefore{_solver.GetSolids()};
        _solidStarts.clear();
        for (auto i{0uz}; i < _solids.size(); ++i) {
            const auto before{std::ranges::find(_solidOwners, _foundSolidOwners[i])};
            _solidStarts.push_back(before != _solidOwners.end() ? solidsBefore[before - _solidOwners.begin()] : _solids[i]);
        }
        _solver.SetSolids(_solidStarts);
        if (_gpuSolver) {
            _gpuSolver->SetSolids(_solidStarts);
        }
        std::swap(_solidOwners, _foundSolidOwners);
    }
    for (uint32_t solid{0}; solid < _solids.size(); ++solid) {
        _solver.MoveSolid(solid, _solids[solid]);
        if (_gpuSolver) {
            _gpuSolver->MoveSolid(solid, _solids[solid]);
        }
    }
}

const TriangleBvh* PhysicsSystem::_findShape(const Handle<MeshAsset> mesh) {
    if (const auto found{std::ranges::find(_shapes, mesh, &MeshShape::Mesh)}; found != _shapes.end()) {
        return found->Triangles.get();
    }
    if (!_meshes || !_meshes->Get(mesh)) {
        return nullptr;
    }
    const auto geometry{_meshes->Read(mesh)};
    return _shapes.emplace_back(mesh, std::make_unique<TriangleBvh>(geometry.Vertices, geometry.Indices)).Triangles.get();
}

#pragma endregion

#pragma region Steps

template<typename Solver>
void PhysicsSystem::_moveAnchors(const entt::registry& registry, Solver& solver, Bodies& bodies, const uint32_t substeps) {
    // The held objects are in the order of their anchors.
    auto held{bodies.Held.begin()};
    for (auto first{0uz}; first < bodies.Anchors.size();) {
        const auto entity{bodies.Anchors[first].Entity};
        auto last{first};
        while (last < bodies.Anchors.size() && bodies.Anchors[last].Entity == entity) {
            ++last;
        }
        const auto isHeld{held != bodies.Held.end() && held->Entity == entity};
        if (registry.valid(entity) && registry.all_of<RelativeTransform>(entity)) {
            const auto world{TransformUtils::ComputeWorldTransform(registry, entity)};
            _anchorTargets.clear();
            for (auto anchor{first}; anchor < last; ++anchor) {
                _anchorTargets.push_back(world.Position + world.Rotation * bodies.Anchors[anchor].LocalPosition - _origin);
            }
            // Where its entity is, or as near as its anchors can be out of the colliders.
            const auto radius{bodies.Anchors[first].Radius};
            const auto wayOut{radius > 0.f ? _findWayOut(_anchorTargets, radius) : glm::vec3{0.f}};
            if (isHeld) {
                const auto position{world.Position - _origin + wayOut};
                const auto moved{position - held->Position};
                // What turns the entity from how it was to how it is, the short way around.
                auto turned{glm::normalize(world.Rotation * glm::conjugate(held->Rotation))};
                if (turned.w < 0.f) {
                    turned = -turned;
                }
                // How far the furthest anchor goes, at the most.
                const auto furthest{glm::length(moved) + 2.f * glm::length(glm::vec3{turned.x, turned.y, turned.z}) * held->Reach};
                const auto followed{HeldTravelShare * VE::Particle::SelfTravelShare * held->SelfDistance * static_cast<float>(substeps)};
                if (furthest > followed) {
                    // Carried as a whole by the first part; the anchors do the rest.
                    const auto carried{1.f - followed / furthest};
                    solver.CarryParticles(held->Particles, held->Position, glm::slerp(glm::quat{0.f, 0.f, 0.f, 1.f}, turned, carried), moved * carried);
                }
                held->Position = position;
                held->Rotation = world.Rotation;
            }
            for (auto anchor{first}; anchor < last; ++anchor) {
                solver.MoveFixedParticle(bodies.Anchors[anchor].Particle, _anchorTargets[anchor - first] + wayOut);
            }
        }
        if (isHeld) {
            ++held;
        }
        first = last;
    }
    assert(held == bodies.Held.end());
}

uint32_t PhysicsSystem::_findSubsteps(const entt::registry& registry, const PhysicsSettings& settings) {
    const auto hasBodies{!_bodies.Held.empty() || !_bodies.Free.empty() || !_gpuBodies.Held.empty() || !_gpuBodies.Free.empty()};
    if (settings.MaxSubsteps <= settings.Substeps || !hasBodies) {
        return settings.Substeps;
    }
    // Where the colliders are, and at the end of the step: the same for both solvers.
    const auto planesNow{_solver.GetPlanes()};
    const auto solidsNow{_solver.GetSolids()};
    assert(planesNow.size() == _planes.size() && solidsNow.size() == _solids.size());

    _movedPlanes.clear();
    for (auto plane{0uz}; plane < _planes.size(); ++plane) {
        // Assigned places: a collider that is still is exactly where it was put.
        if (planesNow[plane].Normal != _planes[plane].Normal || planesNow[plane].Distance != _planes[plane].Distance) {
            _movedPlanes.push_back({.From = planesNow[plane], .To = _planes[plane]});
        }
    }
    _movedSolids.clear();
    for (auto solid{0uz}; solid < _solids.size(); ++solid) {
        const auto& from{solidsNow[solid]};
        const auto& to{_solids[solid]};
        if (from.Position != to.Position || from.Rotation != to.Rotation) {
            // Its center, and its furthest point around it: but a sphere that turns pushes nothing.
            const auto reach{FindReach(to)};
            const auto turned{std::holds_alternative<SolidSphere>(to.Shape) ? 0.f : FindAngle(from.Rotation, to.Rotation) * reach};
            _movedSolids.push_back({.From = from.Position,
                                    .To = to.Position,
                                    .Reach = reach,
                                    .Travel = glm::distance(from.Position, to.Position) + turned});
        }
    }
    if (_movedPlanes.empty() && _movedSolids.empty()) {
        return settings.Substeps;
    }

    // How far the colliders go in the step where an object may be, at the most: within radius of center, or anywhere.
    const auto findTravel{[&](const glm::vec3* const center, const float radius) {
        auto travel{0.f};
        for (const auto& [from, to] : _movedPlanes) {
            // The center, and the rest by how the plane turns. For an object that may be anywhere: the point nearest to the origin.
            const auto point{center ? *center : -from.Distance * from.Normal};
            const auto turned{center ? radius * glm::distance(from.Normal, to.Normal) : 0.f};
            travel = std::max(travel, std::abs(glm::dot(to.Normal, point) + to.Distance - glm::dot(from.Normal, point) - from.Distance) + turned);
        }
        for (const auto& solid : _movedSolids) {
            if (!center || Math::FindDistanceToSegment(*center, solid.From, solid.To) <= radius + solid.Reach) {
                travel = std::max(travel, solid.Travel);
            }
        }
        return travel;
    }};

    // In how many substeps the fastest collider goes no further than the particles of each object may.
    auto substeps{static_cast<float>(settings.Substeps)};
    for (const auto* const bodies : {&_bodies, &_gpuBodies}) {
        for (const auto& held : bodies->Held) {
            // Where its entity was and around where it is going, as far as its particles reach.
            auto radius{held.Reach + HeldStretch * (held.Extent + held.Reach) + held.SelfDistance};
            if (registry.valid(held.Entity) && registry.all_of<RelativeTransform>(held.Entity)) {
                radius += glm::distance(TransformUtils::ComputeWorldTransform(registry, held.Entity).Position - _origin, held.Position);
            }
            substeps = std::max(substeps, findTravel(&held.Position, radius) / (VE::Particle::SelfTravelShare * held.SelfDistance));
        }
        for (const auto& free : bodies->Free) {
            substeps = std::max(substeps, findTravel(nullptr, 0.f) / (VE::Particle::SelfTravelShare * free.SelfDistance));
        }
    }
    return static_cast<uint32_t>(std::min(std::ceil(substeps), static_cast<float>(settings.MaxSubsteps)));
}

glm::vec3 PhysicsSystem::_findWayOut(const std::span<const glm::vec3> points, const float radius) const {
    glm::vec3 wayOut{0.f};
    // Out of one, they may be in another: a few times.
    for (int round{0}; round < WayOutRounds; ++round) {
        auto wasInside{false};
        for (const auto& [normal, distance] : _planes) {
            auto deepest{0.f};
            for (const auto point : points) {
                deepest = std::min(deepest, glm::dot(normal, point + wayOut) + distance - radius);
            }
            if (deepest < -WayOutSlack) {
                wayOut -= deepest * normal;
                wasInside = true;
            }
        }
        for (const auto& solid : _solids) {
            // The way out of the one that is the deepest in it.
            auto deepest{0.f};
            glm::vec3 way{0.f};
            for (const auto point : points) {
                const auto [normal, distance]{FindSurfaceDistance(solid, point + wayOut)};
                if (distance - radius < deepest) {
                    deepest = distance - radius;
                    way = normal;
                }
            }
            if (deepest < -WayOutSlack) {
                wayOut -= deepest * way;
                wasInside = true;
            }
        }
        if (!wasInside) {
            break;
        }
    }
    return wayOut;
}

#pragma endregion

#pragma region Drawing

void PhysicsSystem::_writeClothShapes(entt::registry& registry, const DrawnParticles& particles, const float alpha) const {
    auto* const shapes{registry.ctx().find<ClothShapes>()};
    if (!shapes) {
        return;
    }
    shapes->Shapes.clear();
    shapes->Positions.clear();
    shapes->GpuShapes.clear();
    shapes->GpuPositionBuffer = _gpuSolver ? &_gpuSolver->GetPositionBuffer() : nullptr;
    shapes->GpuPreviousPositionBuffer = _gpuSolver ? &_gpuSolver->GetPreviousPositionBuffer() : nullptr;
    shapes->GpuAlpha = alpha;
    shapes->GpuOrigin = _origin;
    registry.view<const Cloth, const ParticleBody>().each([&](const entt::entity entity, const Cloth&, const ParticleBody& body) {
        const auto [first, count]{body.Particles};
        // The particles of the GPU stay there: who draws them is told where.
        if (body.IsOnGpu) {
            shapes->GpuShapes.push_back({.Entity = entity, .First = first, .Count = count});
            return;
        }
        shapes->Shapes.push_back({.Entity = entity, .First = static_cast<uint32_t>(shapes->Positions.size()), .Count = count});
        for (auto i{first}; i < first + count; ++i) {
            shapes->Positions.push_back(glm::mix(particles.PreviousPositions[i], particles.Positions[i], alpha) + _origin);
        }
    });
}

void PhysicsSystem::_drawDebugLines(entt::registry& registry, const DrawnParticles& drawn, const float alpha) const {
    auto* const debugLines{registry.ctx().find<DebugLines>()};
    if (!debugLines) {
        return;
    }
    registry.view<const ParticleBody>().each([&](const ParticleBody& body) {
        // The ones of the GPU are drawn there: see _writeParticleLines().
        if (body.IsOnGpu) {
            return;
        }
        const auto drawnAt{[&](const uint32_t particle) { return glm::mix(drawn.PreviousPositions[particle], drawn.Positions[particle], alpha) + _origin; }};
        for (auto i{body.Constraints.First}; i < body.Constraints.First + body.Constraints.Count; ++i) {
            debugLines->Add(drawnAt(drawn.Constraints[i].First), drawnAt(drawn.Constraints[i].Second), ConstraintColor);
        }
        // A cross as large as the sphere of each particle that collides.
        for (auto i{body.Particles.First}; i < body.Particles.First + body.Particles.Count; ++i) {
            if (drawn.Radii[i] > 0.f) {
                const auto center{drawnAt(i)};
                for (const auto axis : {glm::vec3{1.f, 0.f, 0.f}, glm::vec3{0.f, 1.f, 0.f}, glm::vec3{0.f, 0.f, 1.f}}) {
                    debugLines->Add(center - axis * drawn.Radii[i], center + axis * drawn.Radii[i], ParticleColor);
                }
            }
        }
    });

    // A grid on each plane, around its entity.
    for (auto plane{0uz}; plane < _planeEntities.size(); ++plane) {
        const auto world{TransformUtils::ComputeWorldTransform(registry, _planeEntities[plane])};
        const auto right{world.Rotation * glm::vec3{1.f, 0.f, 0.f}};
        const auto forward{world.Rotation * glm::vec3{0.f, 0.f, 1.f}};
        constexpr auto halfSize{PlaneGridSpacing * static_cast<float>(PlaneGridHalfLines)};
        for (auto line{-PlaneGridHalfLines}; line <= PlaneGridHalfLines; ++line) {
            const auto offset{PlaneGridSpacing * static_cast<float>(line)};
            debugLines->Add(world.Position + right * offset - forward * halfSize, world.Position + right * offset + forward * halfSize, PlaneColor);
            debugLines->Add(world.Position + forward * offset - right * halfSize, world.Position + forward * offset + right * halfSize, PlaneColor);
        }
    }

    for (const auto& solid : _solids) {
        std::visit([&](const auto& shape) { DrawShape(*debugLines, solid, solid.Position + _origin, shape); }, solid.Shape);
    }
}

void PhysicsSystem::_writeParticleLines(entt::registry& registry, const bool areDrawn, const float alpha) const {
    auto* const lines{registry.ctx().find<ParticleLines>()};
    if (!lines) {
        return;
    }
    *lines = {};
    if (!areDrawn || !_gpuSolver || _gpuSolver->GetParticleCount() == 0) {
        return;
    }
    // Also the free places: particles that do not collide, constraints of no length.
    *lines = {.PositionBuffer = &_gpuSolver->GetPositionBuffer(),
              .PreviousPositionBuffer = &_gpuSolver->GetPreviousPositionBuffer(),
              .RadiusBuffer = &_gpuSolver->GetVelocityBuffer(),
              .ConstraintBuffer = &_gpuSolver->GetDrawnConstraintBuffer(),
              .ParticleCount = static_cast<uint32_t>(_gpuSolver->GetParticleCount()),
              .ConstraintCount = static_cast<uint32_t>(_gpuSolver->GetDistanceConstraints().size()),
              .Alpha = alpha,
              .Origin = _origin,
              .ConstraintColor = ConstraintColor,
              .ParticleColor = ParticleColor};
}

#pragma endregion
