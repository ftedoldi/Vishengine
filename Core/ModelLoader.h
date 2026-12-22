#pragma once

#include "AssetStores/AssetLibrary.h"

#include "assimp/Importer.hpp"
#include "assimp/scene.h"
#include <entt/entt.hpp>

#include <ankerl/unordered_dense.h>

#include <filesystem>
#include <string>
#include <vector>

/**
 * \brief Adds the models of files to a scene.
 */
class ModelLoader {
public:
    /**
     * \brief Makes a loader for a scene.
     * \param registry The registry of the scene. It outlives the loader.
     * \param assets Gets the meshes, the materials and the textures of the models. It outlives the loader.
     */
    ModelLoader(entt::registry& registry, AssetLibrary& assets);

    /**
     * \brief Adds a model to the scene: an entity for each of its nodes that has meshes.
     * \param modelPath The file of the model.
     * \return Whether it could be loaded. If not, the reason is in the log and the scene is as it was.
     */
    [[nodiscard]] bool ImportModel(const std::filesystem::path& modelPath);

private:
    void _processNode(const aiNode* node, const aiScene* scene, entt::entity parentEntity, const aiMatrix4x4& accumulatedTransform);

    [[nodiscard]] Handle<MeshAsset> _loadMesh(const aiMesh* sourceMesh, uint32_t sourceMeshIndex);

    // Null if the material has no texture of that type.
    [[nodiscard]] Handle<Texture> _loadTexture(const aiScene* scene, const aiMaterial* material, aiTextureType type);

    [[nodiscard]] Handle<MaterialAsset> _loadMaterial(const aiScene* scene, uint32_t assimpMaterialIndex);

    entt::registry& _registry;

    AssetLibrary& _assets;

    Assimp::Importer _importer{};

    std::filesystem::path _modelPath{};

    // By index in the scene of Assimp.
    ankerl::unordered_dense::map<uint32_t, Handle<MeshAsset>> _loadedMeshes{};
    ankerl::unordered_dense::map<uint32_t, Handle<MaterialAsset>> _loadedMaterials{};
};
