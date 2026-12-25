#include "SceneColliders.h"

#include "Components/Mesh.h"
#include "Components/MeshNode.h"
#include "Components/Physics/BoxCollider.h"
#include "Components/Physics/CapsuleCollider.h"
#include "Components/Physics/MeshCollider.h"
#include "Components/Physics/PlaneCollider.h"
#include "Components/Physics/SphereCollider.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Core/TransformUtils.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cassert>
#include <span>
#include <utility>
#include <variant>

namespace {

// A sphere stays one under a non-uniform scale, as large as the longest side.
void ScaleShape(SolidSphere& sphere, const glm::vec3 scale) {
    sphere.Radius *= std::max({scale.x, scale.y, scale.z});
}

void ScaleShape(SolidBox& box, const glm::vec3 scale) {
    box.HalfExtents *= scale;
}

// Its axis is along Y. Its ends stay round, and it is as long as its entity makes it.
void ScaleShape(SolidCapsule& capsule, const glm::vec3 scale) {
    const auto halfHeight{(capsule.HalfHeight + capsule.Radius) * scale.y};
    capsule.Radius *= std::max(scale.x, scale.z);
    capsule.HalfHeight = std::max(halfHeight - capsule.Radius, 0.f);
}

void ScaleShape(SolidMesh& mesh, const glm::vec3 scale) {
    mesh.Scale *= scale;
}

// now: the ones of the last call. The ones that were there go on from where they are, the others are where they go.
template<typename Collider>
void FindStarts(GatheredColliders<Collider>& gathered, const std::span<const Collider> now) {
    assert(now.size() == gathered.OwnersBefore.size());
    if (gathered.Owners == gathered.OwnersBefore) {
        gathered.Starts.assign(now.begin(), now.end());
        return;
    }
    gathered.Starts.clear();
    for (auto i{0uz}; i < gathered.Owners.size(); ++i) {
        const auto before{std::ranges::find(gathered.OwnersBefore, gathered.Owners[i])};
        gathered.Starts.push_back(before != gathered.OwnersBefore.end() ? now[before - gathered.OwnersBefore.begin()] : gathered.Targets[i]);
    }
}

}

SceneColliders::SceneColliders(const MeshStore* const meshes) : _meshes{meshes} {}

PhysicsColliders SceneColliders::Gather(const entt::registry& registry, const glm::vec3 origin, const ColliderSet& now) {
    _gatherPlanes(registry, origin);
    FindStarts(_planes, now.Planes);
    _gatherSolids(registry, origin);
    FindStarts(_solids, now.Solids);
    return {.Starts = {.Planes = _planes.Starts, .Solids = _solids.Starts}, .Targets = {.Planes = _planes.Targets, .Solids = _solids.Targets}};
}

void SceneColliders::_gatherPlanes(const entt::registry& registry, const glm::vec3 origin) {
    std::swap(_planes.Owners, _planes.OwnersBefore);
    _planes.Owners.clear();
    _planes.Targets.clear();
    for (const auto entity : registry.view<const PlaneCollider, const RelativeTransform>()) {
        const auto world{TransformUtils::ComputeWorldTransform(registry, entity)};
        const auto normal{glm::normalize(world.Rotation * glm::vec3{0.f, 1.f, 0.f})};
        _planes.Targets.push_back({.Normal = normal, .Distance = -glm::dot(normal, world.Position - origin)});
        _planes.Owners.push_back({.Entity = entity});
    }
}

void SceneColliders::_gatherSolids(const entt::registry& registry, const glm::vec3 origin) {
    std::swap(_solids.Owners, _solids.OwnersBefore);
    _solids.Owners.clear();
    _solids.Targets.clear();
    const auto add{[&](const entt::entity entity, const SolidShape& shape) {
        _addSolid({.Entity = entity, .Kind = shape.index()}, shape, TransformUtils::ComputeWorldTransform(registry, entity), origin);
    }};
    for (const auto [entity, sphere, _] : registry.view<const SphereCollider, const RelativeTransform>().each()) {
        add(entity, SolidSphere{.Radius = sphere.Radius});
    }
    for (const auto [entity, box, _] : registry.view<const BoxCollider, const RelativeTransform>().each()) {
        add(entity, SolidBox{.HalfExtents = box.HalfExtents});
    }
    for (const auto [entity, capsule, _] : registry.view<const CapsuleCollider, const RelativeTransform>().each()) {
        add(entity, SolidCapsule{.Radius = capsule.Radius, .HalfHeight = capsule.HalfHeight});
    }
    // A solid for each mesh of a node that has a MeshCollider: its triangles, where the node is and as large as it is.
    for (const auto [entity, node, _] : registry.view<const MeshCollider, const MeshNode, const RelativeTransform>().each()) {
        const auto world{TransformUtils::ComputeWorldTransform(registry, entity)};
        for (uint32_t part{0}; part < node.Meshes.size(); ++part) {
            const auto* const mesh{registry.valid(node.Meshes[part]) ? registry.try_get<const Mesh>(node.Meshes[part]) : nullptr};
            if (const auto* const triangles{mesh ? _findShape(mesh->Value) : nullptr}) {
                const SolidShape shape{SolidMesh{.Triangles = triangles}};
                _addSolid({.Entity = entity, .Kind = shape.index(), .Part = part}, shape, world, origin);
            }
        }
    }
}

void SceneColliders::_addSolid(const ColliderOwner& owner, const SolidShape& shape, const Transform& world, const glm::vec3 origin) {
    // As large as its entity.
    auto scaled{shape};
    std::visit([&](auto& kind) { ScaleShape(kind, glm::abs(world.Scale)); }, scaled);
    _solids.Targets.push_back({.Shape = scaled, .Position = world.Position - origin, .Rotation = world.Rotation});
    _solids.Owners.push_back(owner);
}

const TriangleBvh* SceneColliders::_findShape(const Handle<MeshAsset> mesh) {
    if (const auto found{std::ranges::find(_shapes, mesh, &MeshShape::Mesh)}; found != _shapes.end()) {
        return found->Triangles.get();
    }
    if (!_meshes || !_meshes->Get(mesh)) {
        return nullptr;
    }
    const auto geometry{_meshes->Read(mesh)};
    return _shapes.emplace_back(mesh, std::make_unique<TriangleBvh>(geometry.Vertices, geometry.Indices)).Triangles.get();
}
