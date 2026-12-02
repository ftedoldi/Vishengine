#pragma once

#include "AssetStores/AssetLibrary.h"
#include "Components/Mesh.h"

#include "assimp/Importer.hpp"
#include "assimp/scene.h"
#include <entt/entt.hpp>

#include <ankerl/unordered_dense.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

class ModelLoader {
public:
    ModelLoader(entt::registry& registry, AssetLibrary& assets);

    // Returns false (and logs the reason) when the model cannot be loaded.
    [[nodiscard]] bool ImportModel(const std::filesystem::path& modelPath);

private:
    void _processNode(const aiNode* node, const aiScene* scene, entt::entity parentEntity, const aiMatrix4x4& accumulatedTransform);

    entt::entity _createNodeEntity(entt::entity parentEntity, const aiMatrix4x4& matrixTransform, const std::string& nodeName) const;

    entt::entity _processMesh(const aiMesh* sourceMesh, uint32_t assimpMeshIndex, const aiScene* scene);

    // Null if the material has no texture of that type.
    [[nodiscard]] Handle<Texture> _loadTexture(const aiScene* scene, const aiMaterial* material, aiTextureType type);

    [[nodiscard]] Handle<MaterialAsset> _loadMaterial(const aiScene* scene, uint32_t assimpMaterialIndex);

    entt::registry& _registry;

    AssetLibrary& _assets;

    Assimp::Importer _importer{};

    std::filesystem::path _modelPath{};

    // By index in the scene of Assimp.
    ankerl::unordered_dense::map<uint32_t, Mesh> _processedMeshes{};
    ankerl::unordered_dense::map<uint32_t, Handle<MaterialAsset>> _loadedMaterials{};
};
