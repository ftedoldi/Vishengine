#include "ClothMeshSystem.h"

#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MeshShapes.h"
#include "Components/BoundingBox.h"
#include "Components/ClothMesh.h"
#include "Components/MeshNode.h"
#include "Components/Physics/EffectBody.h"
#include "Core/Factories/MeshNodeFactory.h"
#include "Core/TransformUtils.h"
#include "DataStructures/Box.h"
#include "Resources/ClothShapes.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <span>

namespace {

// A light grey that shines a little, seen from both sides.
constexpr MaterialAsset ClothLook{.ColorDiffuse = {0.6f, 0.6f, 0.6f, 1.f}, .ColorSpecular = glm::vec3{0.01f}, .IsTwoSided = true};

// The normals of a grid of vertices (row after row, columns in each row), from its neighbors: the direction that the rows and the
// columns turn around at each vertex, which is +Y for a grid that lies flat as MeshShapes::MakeGrid() makes it.
void ComputeGridNormals(const std::span<const glm::vec3> vertices, const uint32_t columns, const std::span<glm::vec3> normals) {
    const auto rows{static_cast<uint32_t>(vertices.size()) / columns};
    for (uint32_t row{0}; row < rows; ++row) {
        for (uint32_t column{0}; column < columns; ++column) {
            // From the vertex before to the one after, or from the vertex itself where there is none.
            const auto alongX{vertices[row * columns + std::min(column + 1, columns - 1)] - vertices[row * columns + (column > 0 ? column - 1 : 0)]};
            const auto alongZ{vertices[std::min(row + 1, rows - 1) * columns + column] - vertices[(row > 0 ? row - 1 : 0) * columns + column]};
            const auto normal{glm::cross(alongZ, alongX)};
            const auto length{glm::length(normal)};
            // Folded onto itself there: no direction is better than another.
            normals[row * columns + column] = length > 0.f ? normal / length : glm::vec3{0.f, 1.f, 0.f};
        }
    }
}

// Of a cloth that is no longer one, or that was made again with other squares.
void RemoveMesh(entt::registry& registry, const entt::entity entity) {
    // Its mesh entity goes, and with it the mesh, which nothing else uses.
    MeshNodeFactory::RemoveMeshes(registry, entity);
    registry.remove<ClothMesh>(entity);
}

}

// The mesh that draws a cloth.
struct ClothMeshSystem::DrawnCloth {
    Handle<MeshAsset> Shape{};
    uint32_t BaseVertex{};
    // How many particles a row has.
    uint32_t Columns{};
};

ClothMeshSystem::ClothMeshSystem(GpuDevice& device, MeshStore& meshes, MaterialStore& materials, const std::filesystem::path& spirvDirectory)
    : _meshes{meshes}, _materials{materials}, _writer{device, spirvDirectory} {}

// It runs before TransformSystem, which places a new mesh with its node in the same frame. So the world transforms are not up to
// date yet, and TransformUtils::ComputeWorldTransform() says where the entities are.
void ClothMeshSystem::Update(entt::registry& registry) {
    const auto* const shapes{registry.ctx().find<const ClothShapes>()};
    if (!shapes) {
        return;
    }
    // The meshes of the cloths that are no longer cloths go with them.
    _gone.assign_range(registry.view<const ClothMesh>(entt::exclude<Cloth>));
    for (const auto entity : _gone) {
        RemoveMesh(registry, entity);
    }
    for (const auto& [entity, first, count] : shapes->Shapes) {
        const auto drawn{_findMesh(registry, entity, count)};
        if (!drawn) {
            continue;
        }
        // The mesh is drawn where its node is: the vertices are in the space of the entity.
        const auto worldToEntity{TransformUtils::ComputeWorldTransform(registry, entity).Invert()};
        _vertices.resize(count);
        _normals.resize(count);
        std::ranges::transform(std::span{shapes->Positions}.subspan(first, count), _vertices.begin(),
                               [&](const glm::vec3 position) { return worldToEntity.TransformPosition(position); });
        ComputeGridNormals(_vertices, drawn->Columns, _normals);
        _meshes.Update(drawn->Shape, _vertices, _normals);
        // What the editor selects and frames it by.
        registry.emplace_or_replace<BoundingBox>(entity, _meshes.Get(drawn->Shape)->Bounds);
    }
    if (const auto* const effects{registry.ctx().find<const PhysicsEffectsState>()}) {
        _moveEffects(registry, *effects);
    }
}

std::optional<ClothMeshSystem::DrawnCloth> ClothMeshSystem::_findMesh(entt::registry& registry, const entt::entity entity, const uint32_t particleCount) {
    if (!registry.valid(entity)) {
        return std::nullopt;
    }
    const auto* const cloth{registry.try_get<const Cloth>(entity)};
    const auto columns{cloth ? cloth->Segments.x + 1 : 0u};
    // Its description may have changed since the physics made its particles: they are no longer the vertices of that grid.
    if (!cloth || columns * (cloth->Segments.y + 1) != particleCount) {
        return std::nullopt;
    }
    // A mesh made for another grid: the cloth was made again with other squares, and gets another.
    if (const auto* const made{registry.try_get<const ClothMesh>(entity)}) {
        if (const auto* const madeMesh{_meshes.Get(made->Shape)}; !madeMesh || madeMesh->VertexCount != particleCount) {
            RemoveMesh(registry, entity);
        }
    }
    if (!registry.any_of<ClothMesh, MeshNode>(entity)) {
        _makeMesh(registry, entity, *cloth);
    }
    const auto* const clothMesh{registry.try_get<const ClothMesh>(entity)};
    const auto* const mesh{clothMesh ? _meshes.Get(clothMesh->Shape) : nullptr};
    if (!mesh || mesh->VertexCount != particleCount) {
        return std::nullopt;
    }
    return DrawnCloth{.Shape = clothMesh->Shape, .BaseVertex = mesh->BaseVertex, .Columns = columns};
}

void ClothMeshSystem::_makeMesh(entt::registry& registry, const entt::entity entity, const Cloth& cloth) {
    const auto shape{_meshes.Add(MeshShapes::MakeGrid(cloth.Size * 0.5f, cloth.Segments))};
    MeshNodeFactory::AddMeshes(registry, entity, _meshes, std::array{MeshNodeFactory::MeshPart{.Shape = shape, .Look = _materials.FindOrAdd(ClothLook)}});
    // Its vertices are the flat grid, until they are moved.
    registry.emplace<ClothMesh>(entity, shape, _meshes.Get(shape)->Bounds);
}

void ClothMeshSystem::_moveEffects(entt::registry& registry, const PhysicsEffectsState& effects) {
    // Before the vertices of this frame are written: the boxes are the ones of the cloths of an earlier frame.
    _takeBounds(registry);

    _effects.clear();
    _effectEntities.clear();
    if (!effects.PositionBuffer) {
        return;
    }
    // The particles are relative to the origin of the physics, the vertices to the entity.
    const auto originToWorld{glm::translate(glm::mat4{1.f}, effects.Origin)};
    for (const auto [entity, _, body] : registry.view<const Cloth, const EffectBody>().each()) {
        const auto [first, count]{body.Particles};
        if (const auto drawn{_findMesh(registry, entity, count)}) {
            const auto worldToEntity{TransformUtils::ComputeWorldTransform(registry, entity).Invert()};
            _effects.push_back({.ParticleToVertex = worldToEntity.ToMatrix() * originToWorld,
                                .FirstParticle = first,
                                .VertexCount = count,
                                .Columns = drawn->Columns,
                                .BaseVertex = drawn->BaseVertex});
            _effectEntities.push_back(entity);
        }
    }
    if (_effects.empty()) {
        return;
    }
    // The buffers of the meshes are asked for now: making a mesh may have changed them.
    _writer.Write(_effects, _effectEntities,
                  {.Positions = *effects.PositionBuffer, .PreviousPositions = *effects.PreviousPositionBuffer, .Alpha = effects.Alpha},
                  {.Positions = _meshes.GetPositionBuffer(), .Normals = _meshes.GetNormalBuffer()});
}

void ClothMeshSystem::_takeBounds(entt::registry& registry) {
    for (const auto& [entity, read] : _writer.TakeBounds()) {
        auto* const clothMesh{registry.valid(entity) ? registry.try_get<ClothMesh>(entity) : nullptr};
        if (!clothMesh || !_meshes.Get(clothMesh->Shape)) {
            continue;
        }
        // The vertices have moved since: as far again as since the box was read the time before, if they go on that way.
        const Box enlarged{read.Min - glm::max(clothMesh->ReadBounds.Min - read.Min, 0.f), read.Max + glm::max(read.Max - clothMesh->ReadBounds.Max, 0.f)};
        clothMesh->ReadBounds = read;
        _meshes.SetBounds(clothMesh->Shape, enlarged);
        // What the editor selects and frames it by.
        registry.emplace_or_replace<BoundingBox>(entity, enlarged);
    }
}
