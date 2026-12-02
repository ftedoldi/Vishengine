#include "ModelLoader.h"

#include "Components/BoundingBox.h"
#include "Components/BoundingSphere.h"
#include "Components/Material.h"
#include "Components/MeshNode.h"
#include "Components/Name.h"
#include "Components/Transforms/WorldTransform.h"
#include "DataStructures/Box.h"
#include "Core/Log.h"
#include "Core/TransformUtils.h"
#include "Platform/Paths.h"

#include "assimp/postprocess.h"

#include <filesystem>
#include <limits>
#include <ranges>
#include <unordered_map>
#include <utility>

namespace {

Transform DecomposeMatrixIntoTransform(const aiMatrix4x4& transformMatrix) {
    aiVector3D aiScaling{};
    aiVector3D aiTranslation{};
    aiQuaternion aiRotation{};
    transformMatrix.Decompose(aiScaling, aiRotation, aiTranslation);

    return Transform{{aiTranslation.x, aiTranslation.y, aiTranslation.z},
        {aiRotation.x, aiRotation.y, aiRotation.z, aiRotation.w},
        (aiScaling.x + aiScaling.y + aiScaling.z) / 3.f};
}

}

ModelLoader::ModelLoader(entt::registry& registry, AssetLibrary& assets) : _registry{registry}, _assets{assets} {}

bool ModelLoader::ImportModel(const std::filesystem::path& modelPath) {
    // Assimp paths are UTF-8.
    const auto utf8ModelPath{Paths::ToUtf8(modelPath)};
    const auto* const scene{_importer.ReadFile(utf8ModelPath,aiProcess_Triangulate | aiProcess_JoinIdenticalVertices | aiProcess_FlipUVs | aiProcess_OptimizeMeshes/* | aiProcess_OptimizeGraph*/)};
    if (!scene || !scene->mRootNode || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE)) {
        Log::Error("Failed to load model '{}': {}", utf8ModelPath, _importer.GetErrorString());
        _importer.FreeScene();
        return false;
    }

    _modelPath = modelPath;
    // The indices of Assimp are only meaningful within a single scene.
    _processedMeshes.clear();
    _loadedMaterials.clear();

    _processNode(scene->mRootNode, scene, entt::null, aiMatrix4x4{});
    _importer.FreeScene();
    return true;
}

void ModelLoader::_processNode(const aiNode* const node,
                               const aiScene* const scene,
                               entt::entity parentEntity,
                               const aiMatrix4x4& accumulatedTransform) {
    // Accumulate this node's local transform on top of all ancestor transforms.
    aiMatrix4x4 worldTransform{accumulatedTransform * node->mTransformation};

    if (node->mNumMeshes > 0) {
        // Create a node entity that holds the accumulated transform.
        // All mesh entities for this node become children of this node entity
        // with identity transforms, keeping the hierarchy correct even when
        // a single node contains multiple meshes.
        const auto nodeEntity{_createNodeEntity(parentEntity, worldTransform, node->mName.C_Str())};

        // Pass 1: compute bounding box (min/max) and sphere center (average vertex)
        // Streaming over Assimp data - no large intermediate buffer needed.
        glm::vec3 bboxMin{std::numeric_limits<float>::max()};
        glm::vec3 bboxMax{std::numeric_limits<float>::lowest()};
        glm::vec3 sphereCenter{};
        uint32_t totalVertices{};
        for (uint32_t i{0}; i < node->mNumMeshes; ++i) {
            const auto* const mesh{scene->mMeshes[node->mMeshes[i]]};
            for (uint32_t v{0}; v < mesh->mNumVertices; ++v) {
                const glm::vec3 pos{mesh->mVertices[v].x, mesh->mVertices[v].y, mesh->mVertices[v].z};
                bboxMin = glm::min(bboxMin, pos);
                bboxMax = glm::max(bboxMax, pos);
                sphereCenter += pos;
            }
            totalVertices += mesh->mNumVertices;
        }
        sphereCenter /= static_cast<float>(totalVertices);

        auto& meshNodeChildren{_registry.get<MeshNode>(nodeEntity).Meshes};
        for (uint32_t i{0}; i < node->mNumMeshes; ++i) {
            const auto sourceMeshIndex{node->mMeshes[i]};
            const auto* const sourceMesh{scene->mMeshes[sourceMeshIndex]};
            const auto mesh{_processMesh(sourceMesh, sourceMeshIndex, scene)};
            _registry.emplace<MeshOwner>(mesh, nodeEntity);
            meshNodeChildren.push_back(mesh);
        }

        // Pass 2: compute sphere radius (requires center from pass 1)
        float radiusSquared{};
        for (uint32_t i{0}; i < node->mNumMeshes; ++i) {
            const auto* const mesh{scene->mMeshes[node->mMeshes[i]]};
            for (uint32_t v{0}; v < mesh->mNumVertices; ++v) {
                const glm::vec3 pos{mesh->mVertices[v].x, mesh->mVertices[v].y, mesh->mVertices[v].z};
                const auto delta{pos - sphereCenter};
                radiusSquared = std::max(radiusSquared, glm::dot(delta, delta));
            }
        }

        _registry.emplace<BoundingSphere>(nodeEntity, sphereCenter, glm::sqrt(radiusSquared));
        _registry.emplace<BoundingBox>(nodeEntity, Box{bboxMin, bboxMax});
        worldTransform = aiMatrix4x4{};
        parentEntity = nodeEntity;
    }

    for(uint32_t i{0}; i < node->mNumChildren; ++i) {
        _processNode(node->mChildren[i], scene, parentEntity, worldTransform);
    }
}

entt::entity ModelLoader::_createNodeEntity(const entt::entity parentEntity, const aiMatrix4x4& matrixTransform, std::string nodeName) const {
    const auto nodeEntity{_registry.create()};

    _registry.emplace<Name>(nodeEntity).Value = std::move(nodeName);

    TransformUtils::AddTransform(_registry, nodeEntity, DecomposeMatrixIntoTransform(matrixTransform), parentEntity);
    _registry.emplace<MeshNode>(nodeEntity);

    return nodeEntity;
}

entt::entity ModelLoader::_processMesh(const aiMesh* const sourceMesh, const uint32_t assimpMeshIndex, const aiScene* const scene) {
    const auto meshEntity{_registry.create()};
    _registry.emplace<WorldTransform>(meshEntity);

    if (const auto it{_processedMeshes.find(assimpMeshIndex)}; it != _processedMeshes.end()) {
        _registry.emplace<Mesh>(meshEntity, it->second);
        _registry.emplace<Material>(meshEntity, _loadMaterial(scene, sourceMesh->mMaterialIndex));
        return meshEntity;
    }

    std::vector<glm::vec3> vertices{};
    std::vector<glm::vec2> textureCoords{};
    std::vector<uint32_t> indices{};
    std::vector<glm::vec3> normals{};

    vertices.reserve(sourceMesh->mNumVertices);
    normals.reserve(sourceMesh->mNumVertices);
    textureCoords.reserve(sourceMesh->mNumVertices);
    // The importer makes triangles of every face.
    indices.reserve(static_cast<std::size_t>(sourceMesh->mNumFaces) * 3);

    // Process vertices
    for(uint32_t i{0}; i < sourceMesh->mNumVertices; ++i) {
        vertices.emplace_back(sourceMesh->mVertices[i].x, sourceMesh->mVertices[i].y, sourceMesh->mVertices[i].z);

        if(sourceMesh->HasNormals()) {
            normals.emplace_back(sourceMesh->mNormals[i].x, sourceMesh->mNormals[i].y, sourceMesh->mNormals[i].z);
        } else {
            normals.emplace_back(0.f, 1.f, 0.f);
        }

        if(sourceMesh->mTextureCoords[0]) {
            textureCoords.emplace_back(sourceMesh->mTextureCoords[0][i].x, sourceMesh->mTextureCoords[0][i].y);
        }
        else {
            textureCoords.emplace_back(0.f, 0.f);
        }
    }

    // Process indices
    for(uint32_t i{0}; i < sourceMesh->mNumFaces; ++i) {
        // A reference: a copy of an aiFace allocates its own array of indices.
        const auto& face{sourceMesh->mFaces[i]};
        for(uint32_t j{0}; j < face.mNumIndices; ++j) {
            indices.push_back(face.mIndices[j]);
        }
    }

    const Mesh mesh{_assets.Meshes.Add({
            std::move(vertices),
            std::move(indices),
            std::move(textureCoords),
            std::move(normals)})};

    _processedMeshes.emplace(assimpMeshIndex, mesh);
    _registry.emplace<Mesh>(meshEntity, mesh);

    _registry.emplace<Material>(meshEntity, _loadMaterial(scene, sourceMesh->mMaterialIndex));

    return meshEntity;
}

Handle<Texture> ModelLoader::_loadTexture(const aiScene* const scene, const aiMaterial* const material, const aiTextureType type) {
    aiString textureName{};
    if (material->Get(AI_MATKEY_TEXTURE(type, 0), textureName) != AI_SUCCESS) {
        // Looking for an embedded texture with an empty name would return the first unnamed one.
        return {};
    }
    if (const auto* const embeddedTexture{scene->GetEmbeddedTexture(textureName.C_Str())}) {
        return _assets.Textures.LoadEmbedded(_modelPath, textureName.C_Str(), embeddedTexture);
    }
    return _assets.Textures.Load(_modelPath.parent_path() / Paths::FromUtf8(textureName.C_Str()));
}

Handle<MaterialAsset> ModelLoader::_loadMaterial(const aiScene* const scene, const uint32_t assimpMaterialIndex) {
    if (const auto it{_loadedMaterials.find(assimpMaterialIndex)}; it != _loadedMaterials.end()) {
        return it->second;
    }

    Handle<Texture> textureDiffuse{};
    Handle<Texture> textureSpecular{};
    glm::vec4 diffuseColor{};
    glm::vec3 specularColor{};

    const auto * const sourceMaterial{scene->mMaterials[assimpMaterialIndex]};
    if(sourceMaterial->GetTextureCount(aiTextureType_DIFFUSE) > 0) [[likely]]{
        textureDiffuse = _loadTexture(scene, sourceMaterial, aiTextureType_DIFFUSE);
    } else [[unlikely]] {
        aiColor4D diffuseColor4D{};
        if(sourceMaterial->Get(AI_MATKEY_COLOR_DIFFUSE, diffuseColor4D) == AI_SUCCESS) {
            // This part of code is never reached thanks to a bug in Assimp: https://github.com/assimp/assimp/issues/6179?issue=assimp%7Cassimp%7C5543
            diffuseColor = {diffuseColor4D.r, diffuseColor4D.g, diffuseColor4D.b, diffuseColor4D.a};
        } else {
            // No color? You get a full black model :)
            diffuseColor = {0, 0, 0, 1};
            Log::Warning("Material '{}' has neither a diffuse texture nor a diffuse color", sourceMaterial->GetName().C_Str());
        }
    }

    if(sourceMaterial->GetTextureCount(aiTextureType_SPECULAR) > 0) [[likely]] {
        textureSpecular = _loadTexture(scene, sourceMaterial, aiTextureType_SPECULAR);
    } else [[unlikely]] {
        aiColor3D specular{};

        if(sourceMaterial->Get(AI_MATKEY_COLOR_SPECULAR, specular) == AI_SUCCESS) {
            specularColor = {specular.r, specular.g, specular.b};
        }
    }

    const auto textureNormal{_loadTexture(scene, sourceMaterial, aiTextureType_NORMALS)};

    const auto material{_assets.Materials.FindOrAdd({textureDiffuse, textureSpecular, textureNormal, diffuseColor, specularColor})};
    _loadedMaterials.emplace(assimpMaterialIndex, material);
    return material;
}
