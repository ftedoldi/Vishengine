#include "ParticleMeshSystem.h"

#include "AssetStores/Handle.h"
#include "AssetStores/MeshAsset.h"
#include "Components/BoundingBox.h"
#include "Components/MeshNode.h"
#include "Components/ParticleMesh.h"
#include "Components/Physics/Cloth.h"
#include "Components/Physics/EffectBody.h"
#include "Components/Physics/Rope.h"
#include "Core/Factories/MeshNodeFactory.h"
#include "Core/TransformUtils.h"
#include "DataStructures/Box.h"
#include "Math/Geometry.h"
#include "RenderingComponents/ParticleSurfaces.h"
#include "Shaders/GlslShaders/Particles/RopeConstants.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/vector_relational.hpp>

#include <algorithm>
#include <array>
#include <span>

namespace {

// Of an object that is no longer one, or that was made again with other particles.
void RemoveMesh(entt::registry& registry, const entt::entity entity) {
    // Its mesh entity goes, and with it the mesh, which nothing else uses.
    MeshNodeFactory::RemoveMeshes(registry, entity);
    registry.remove<ParticleMesh>(entity);
}

// The normal that a surface with this one has before the scale that it is drawn with.
glm::vec3 UndoScale(const glm::vec3 normal, const glm::vec3 scale) {
    const auto isFlat{glm::equal(scale, glm::vec3{0.f})};
    if (!glm::any(isFlat)) {
        return glm::normalize(normal * scale);
    }
    // It is drawn flat: it faces the axis without size, on the side where the surface does.
    const auto alongAxis{normal * glm::vec3{isFlat}};
    return glm::normalize(glm::length(alongAxis) > 0.f ? alongAxis : glm::vec3{isFlat});
}

// The particles are in meters, whatever the scale of the entity, which its mesh is drawn with: what it does is undone in the vertices.
void UndoScale(const glm::vec3 scale, const std::span<glm::vec3> vertices, const std::span<glm::vec3> normals) {
    for (auto& vertex : vertices) {
        vertex = Math::DivideOrZero(vertex, scale);
    }
    for (auto& normal : normals) {
        normal = UndoScale(normal, scale);
    }
}

#pragma region What the shaders read of an object

void Describe(WrittenObject& object, const Cloth& cloth) { object.Columns = cloth.Segments.x + 1; }

void Describe(WrittenObject& object, const Rope& rope) { object.Radius = VE::ParticleSurfaces::FindDrawnRadius(rope); }

// A cloth has an invocation for each vertex, a rope one for each vertex of a ring.
uint32_t CountInvocations(const Cloth& cloth) { return VE::ParticleSurfaces::CountParticles(cloth); }

uint32_t CountInvocations(const Rope&) { return VE::RopeTube::Sides + 1; }

#pragma endregion

}

// The mesh that draws an object.
struct ParticleMeshSystem::DrawnObject {
    Handle<MeshAsset> Mesh{};
    uint32_t BaseVertex{};
    uint32_t VertexCount{};
};

ParticleMeshSystem::ParticleMeshSystem(GpuDevice& device, MeshStore& meshes, MaterialStore& materials, const std::filesystem::path& spirvDirectory)
    : _meshes{meshes},
      _materials{materials},
      _clothWriter{device, spirvDirectory / "ClothVertices.spv"},
      _ropeWriter{device, spirvDirectory / "RopeVertices.spv"} {}

// It runs before TransformSystem, which places a new mesh with its node in the same frame. So the world transforms are not up to
// date yet, and TransformUtils::ComputeWorldTransform() says where the entities are.
void ParticleMeshSystem::Update(entt::registry& registry) {
    const auto* const drawn{registry.ctx().find<const DrawnParticles>()};
    if (!drawn) {
        return;
    }
    // The meshes of what is no longer there go with it.
    _gone.assign_range(registry.view<const ParticleMesh>(entt::exclude<Cloth, Rope>));
    for (const auto entity : _gone) {
        RemoveMesh(registry, entity);
    }
    for (const auto& object : drawn->Objects) {
        if (!registry.valid(object.Entity)) {
            continue;
        }
        if (const auto* const cloth{registry.try_get<const Cloth>(object.Entity)}) {
            _move(registry, *drawn, object, *cloth);
        } else if (const auto* const rope{registry.try_get<const Rope>(object.Entity)}) {
            _move(registry, *drawn, object, *rope);
        }
    }
    if (const auto* const effects{registry.ctx().find<const PhysicsEffectsState>()}) {
        _moveEffects(registry, registry.view<const Cloth, const EffectBody>(), *effects, _clothWriter);
        _moveEffects(registry, registry.view<const Rope, const EffectBody>(), *effects, _ropeWriter);
    }
}

template<typename Description>
std::optional<ParticleMeshSystem::DrawnObject> ParticleMeshSystem::_findMesh(entt::registry& registry, const entt::entity entity, const Description& description,
                                                                             const uint32_t particleCount) {
    // Its description may have changed since the physics made its particles: they are no longer the ones that its mesh is around.
    if (VE::ParticleSurfaces::CountParticles(description) != particleCount) {
        return std::nullopt;
    }
    const auto* made{registry.try_get<const ParticleMesh>(entity)};
    const auto* mesh{made ? _meshes.Get(made->Mesh) : nullptr};
    // A mesh made for other particles: the object was made again, and gets another.
    if (made && (!mesh || mesh->VertexCount != VE::ParticleSurfaces::CountVertices(description))) {
        RemoveMesh(registry, entity);
        made = nullptr;
    }
    if (!made) {
        if (registry.all_of<MeshNode>(entity)) {
            return std::nullopt;
        }
        const auto meshHandle{_meshes.Add(VE::ParticleSurfaces::MakeMesh(description))};
        const auto material{_materials.FindOrAdd(VE::ParticleSurfaces::MakeMaterial(description))};
        MeshNodeFactory::AddMeshes(registry, entity, _meshes, std::array{MeshNodeFactory::MeshPart{.Mesh = meshHandle, .Material = material}});
        // As it is at rest, until its vertices are moved.
        mesh = _meshes.Get(meshHandle);
        made = &registry.emplace<ParticleMesh>(entity, meshHandle, mesh->Bounds);
    }
    return DrawnObject{.Mesh = made->Mesh, .BaseVertex = mesh->BaseVertex, .VertexCount = mesh->VertexCount};
}

template<typename Description>
void ParticleMeshSystem::_move(entt::registry& registry, const DrawnParticles& drawn, const DrawnParticles::Object& object, const Description& description) {
    const auto mesh{_findMesh(registry, object.Entity, description, object.Count)};
    if (!mesh) {
        return;
    }
    // The mesh is drawn where its node is: the vertices are in the space of the entity.
    const auto world{TransformUtils::ComputeWorldTransform(registry, object.Entity)};
    const auto toEntity{world.InvertWithoutScale()};
    _particles.resize(object.Count);
    std::ranges::transform(std::span{drawn.Positions}.subspan(object.First, object.Count), _particles.begin(),
                           [&](const glm::vec3 position) { return toEntity.TransformPosition(position); });
    _vertices.resize(mesh->VertexCount);
    _normals.resize(mesh->VertexCount);
    VE::ParticleSurfaces::MoveVertices(description, _particles, _vertices, _normals);
    UndoScale(world.Scale, _vertices, _normals);
    _meshes.Update(mesh->Mesh, _vertices, _normals);
    // What the editor selects and frames it by.
    registry.emplace_or_replace<BoundingBox>(object.Entity, _meshes.Get(mesh->Mesh)->Bounds);
}

template<typename EntityView>
void ParticleMeshSystem::_moveEffects(entt::registry& registry, const EntityView& objects, const PhysicsEffectsState& effects, ParticleVertexWriter& writer) {
    // Before the vertices of this frame are written: the boxes are the ones of the objects of an earlier frame.
    _takeBounds(registry, writer);

    _effects.clear();
    _effectEntities.clear();
    if (!effects.PositionBuffer) {
        return;
    }
    // The particles are relative to the origin of the physics, the vertices to the entity.
    const auto originToWorld{glm::translate(glm::mat4{1.f}, effects.Origin)};
    uint32_t invocationCount{0};
    for (const auto [entity, description, body] : objects.each()) {
        const auto [first, count]{body.Particles};
        const auto mesh{_findMesh(registry, entity, description, count)};
        if (!mesh) {
            continue;
        }
        const auto world{TransformUtils::ComputeWorldTransform(registry, entity)};
        WrittenObject object{.ParticleToEntity = world.InvertWithoutScale().ToMatrix() * originToWorld,
                             .FirstParticle = first,
                             .ParticleCount = count,
                             .BaseVertex = mesh->BaseVertex,
                             .Scale = world.Scale};
        Describe(object, description);
        _effects.push_back(object);
        _effectEntities.push_back(entity);
        invocationCount = std::max(invocationCount, CountInvocations(description));
    }
    if (_effects.empty()) {
        return;
    }
    // The buffers of the meshes are asked for now: making a mesh may have changed them.
    writer.Write(_effects, _effectEntities, invocationCount,
                 {.Positions = *effects.PositionBuffer, .PreviousPositions = *effects.PreviousPositionBuffer, .Alpha = effects.Alpha},
                 {.Positions = _meshes.GetPositionBuffer(), .Normals = _meshes.GetNormalBuffer()});
}

void ParticleMeshSystem::_takeBounds(entt::registry& registry, ParticleVertexWriter& writer) {
    for (const auto& [entity, read] : writer.TakeBounds()) {
        auto* const particleMesh{registry.valid(entity) ? registry.try_get<ParticleMesh>(entity) : nullptr};
        if (!particleMesh || !_meshes.Get(particleMesh->Mesh)) {
            continue;
        }
        // The vertices have moved since: as far again as since the box was read the time before, if they go on that way.
        const Box enlarged{read.Min - glm::max(particleMesh->ReadBounds.Min - read.Min, 0.f), read.Max + glm::max(read.Max - particleMesh->ReadBounds.Max, 0.f)};
        particleMesh->ReadBounds = read;
        _meshes.SetBounds(particleMesh->Mesh, enlarged);
        // What the editor selects and frames it by.
        registry.emplace_or_replace<BoundingBox>(entity, enlarged);
    }
}
