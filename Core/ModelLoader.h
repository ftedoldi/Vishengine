#pragma once

#include "AssetStores/AssetLibrary.h"
#include "Components/ModelNode.h"

#include "assimp/Importer.hpp"
#include "assimp/scene.h"
#include <entt/entt.hpp>

#include <ankerl/unordered_dense.h>
#include <glm/mat3x3.hpp>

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

    /**
     * \brief Gives their meshes to the entities that have a ModelNode and are not drawn yet, as the ones of a scene file.
     *  When the model, or its node, is not there any more the entity stays without, and the reason is in the log.
     */
    void AddMissingMeshes();

private:
    // A mesh of a model, and what it was stretched by when it was made.
    struct StretchedMesh {
        glm::mat3 Stretch{1.f};
        Handle<MeshAsset> Mesh{};
    };

    // Null when the file cannot be read, with the reason in the log. Valid until FreeScene() of the importer.
    [[nodiscard]] const aiScene* _read(const std::filesystem::path& modelPath);

    // stretch: what the transform of the entity cannot do, which its meshes are made with.
    void _addMeshes(const aiNode* node, const aiScene* scene, entt::entity entity, const glm::mat3& stretch);

    [[nodiscard]] Handle<MeshAsset> _loadMesh(const aiMesh* sourceMesh, uint32_t sourceMeshIndex, const glm::mat3& stretch);

    // Null if the material has no texture of that type.
    [[nodiscard]] Handle<Texture> _loadTexture(const aiScene* scene, const aiMaterial* material, aiTextureType type);

    [[nodiscard]] Handle<MaterialAsset> _loadMaterial(const aiScene* scene, uint32_t assimpMaterialIndex);

    entt::registry& _registry;

    AssetLibrary& _assets;

    Assimp::Importer _importer{};

    // The model that is being read.
    std::filesystem::path _modelPath{};

    // What a ModelNode calls it.
    std::string _modelName{};

    // By index in the scene of Assimp. A mesh is made once for each stretch that a node gives it.
    ankerl::unordered_dense::map<uint32_t, std::vector<StretchedMesh>> _loadedMeshes{};
    ankerl::unordered_dense::map<uint32_t, Handle<MaterialAsset>> _loadedMaterials{};
};
