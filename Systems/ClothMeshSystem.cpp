#include "ClothMeshSystem.h"

#include "AssetStores/MaterialStore.h"
#include "AssetStores/MeshShapes.h"
#include "AssetStores/MeshStore.h"
#include "Components/BoundingBox.h"
#include "Components/ClothMesh.h"
#include "Components/MeshNode.h"
#include "Core/MeshNodeFactory.h"
#include "Core/TransformUtils.h"
#include "Resources/ClothShapes.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <span>

namespace {

// A light grey that shines a little, seen from both sides.
const MaterialAsset ClothLook{.ColorDiffuse = {0.8f, 0.8f, 0.8f, 1.f}, .ColorSpecular = glm::vec3{0.1f}, .IsTwoSided = true};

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

}

ClothMeshSystem::ClothMeshSystem(MeshStore& meshes, MaterialStore& materials) : _meshes{meshes}, _materials{materials} {}

void ClothMeshSystem::Update(entt::registry& registry) {
    const auto* const shapes{registry.ctx().find<const ClothShapes>()};
    if (!shapes) {
        return;
    }
    for (const auto& [entity, first, count] : shapes->Shapes) {
        if (!registry.valid(entity)) {
            continue;
        }
        const auto* const cloth{registry.try_get<const Cloth>(entity)};
        const auto columns{cloth ? cloth->Segments.x + 1 : 0u};
        // Its description may have changed since the physics made its particles: they are no longer the vertices of that grid.
        if (!cloth || columns * (cloth->Segments.y + 1) != count) {
            continue;
        }
        if (!registry.any_of<ClothMesh, MeshNode>(entity)) {
            _makeMesh(registry, entity, *cloth);
        }
        const auto* const clothMesh{registry.try_get<const ClothMesh>(entity)};
        const auto* const mesh{clothMesh ? _meshes.Get(clothMesh->Shape) : nullptr};
        if (!mesh || mesh->VertexCount != count) {
            continue;
        }

        // The mesh is drawn where its node is: the vertices are in the space of the entity.
        const auto worldToEntity{TransformUtils::ComputeWorldTransform(registry, entity).Invert()};
        _vertices.resize(count);
        _normals.resize(count);
        std::ranges::transform(std::span{shapes->Positions}.subspan(first, count), _vertices.begin(),
                               [&](const glm::vec3 position) { return worldToEntity.TransformPosition(position); });
        ComputeGridNormals(_vertices, columns, _normals);
        _meshes.Update(clothMesh->Shape, _vertices, _normals);
        // What the editor selects and frames it by.
        registry.emplace_or_replace<BoundingBox>(entity, mesh->Bounds);
    }
}

void ClothMeshSystem::_makeMesh(entt::registry& registry, const entt::entity entity, const Cloth& cloth) {
    const auto shape{_meshes.Add(MeshShapes::MakeGrid(cloth.Size * 0.5f, cloth.Segments))};
    MeshNodeFactory::AddMeshes(registry, entity, _meshes, std::array{MeshNodeFactory::MeshPart{.Shape = shape, .Look = _materials.FindOrAdd(ClothLook)}});
    registry.emplace<ClothMesh>(entity, shape);
}
