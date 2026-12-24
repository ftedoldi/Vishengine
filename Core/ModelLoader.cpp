#include "ModelLoader.h"

#include "AssetStores/Texture.h"
#include "Components/MeshNode.h"
#include "Components/Name.h"
#include "Components/RenderingComponents.h"
#include "Core/Log.h"
#include "Core/Factories/MeshNodeFactory.h"
#include "Core/TransformUtils.h"
#include "Platform/Paths.h"

#include "assimp/postprocess.h"

#include <algorithm>
#include <filesystem>
#include <ranges>
#include <string_view>
#include <vector>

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

// The key, in the extras of a node of a glTF file, of the names of the RenderLayers that do not draw it, separated by commas.
constexpr std::string_view HiddenInLayersKey{"HiddenInLayers"};

// The layers that node names in its extras: none when it names none.
RenderLayers ReadHiddenLayers(const aiNode* const node) {
    RenderLayers layers{};
    aiString names{};
    if (!node->mMetaData || !node->mMetaData->Get(std::string{HiddenInLayersKey}, names)) {
        return layers;
    }
    for (const auto part : std::string_view{names.C_Str()} | std::views::split(',')) {
        auto name{std::string_view{part}};
        name.remove_prefix(std::min(name.find_first_not_of(' '), name.size()));
        name = name.substr(0, name.find_last_not_of(' ') + 1);
        if (const auto layer{FindRenderLayer(name)}) {
            layers.Add(*layer);
        } else {
            Log::Warning("The node '{}' is hidden in '{}', which is not a layer", node->mName.C_Str(), name);
        }
    }
    return layers;
}

// The nodes of a model that have meshes, by name, the ones with the same name in the order of the model.
using NodesByName = ankerl::unordered_dense::map<std::string, std::vector<const aiNode*>>;

// In the order in which ImportModel() makes the entities, which is what ModelNode::Occurrence counts.
void CollectNodes(const aiNode* const node, NodesByName& nodes) {
    if (node->mNumMeshes > 0) {
        nodes[node->mName.C_Str()].push_back(node);
    }
    for (uint32_t i{0}; i < node->mNumChildren; ++i) {
        CollectNodes(node->mChildren[i], nodes);
    }
}

// Null when the model does not have it.
const aiNode* FindNode(const NodesByName& nodes, const ModelNode& wanted) {
    const auto found{nodes.find(wanted.Node)};
    return found != nodes.end() && wanted.Occurrence < found->second.size() ? found->second[wanted.Occurrence] : nullptr;
}

}

ModelLoader::ModelLoader(entt::registry& registry, AssetLibrary& assets) : _registry{registry}, _assets{assets} {}

bool ModelLoader::ImportModel(const std::filesystem::path& modelPath) {
    const auto* const scene{_read(modelPath)};
    if (!scene) {
        return false;
    }
    _processNode(scene->mRootNode, scene, entt::null, aiMatrix4x4{});
    _importer.FreeScene();
    return true;
}

void ModelLoader::AddMissingMeshes() {
    // Each model is read once. Collected first: the meshes are entities too.
    ankerl::unordered_dense::map<std::string, std::vector<entt::entity>> entitiesByModel{};
    for (const auto [entity, node] : _registry.view<const ModelNode>(entt::exclude<MeshNode>).each()) {
        entitiesByModel[node.Model].push_back(entity);
    }
    for (const auto& [model, entities] : entitiesByModel) {
        const auto* const scene{_read(Paths::FindAsset(model))};
        if (!scene) {
            continue;
        }
        NodesByName nodes{};
        CollectNodes(scene->mRootNode, nodes);
        for (const auto entity : entities) {
            const auto& wanted{_registry.get<const ModelNode>(entity)};
            if (const auto* const node{FindNode(nodes, wanted)}) {
                _addMeshes(node, scene, entity);
            } else {
                Log::Warning("The model '{}' does not have the node '{}' any more: its entity is not drawn", model, wanted.Node);
            }
        }
        _importer.FreeScene();
    }
}

const aiScene* ModelLoader::_read(const std::filesystem::path& modelPath) {
    // Assimp paths are UTF-8.
    const auto utf8ModelPath{Paths::ToUtf8(modelPath)};
    const auto* const scene{_importer.ReadFile(utf8ModelPath,aiProcess_Triangulate | aiProcess_JoinIdenticalVertices | aiProcess_FlipUVs | aiProcess_OptimizeMeshes/* | aiProcess_OptimizeGraph*/)};
    if (!scene || !scene->mRootNode || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE)) {
        Log::Error("Failed to load model '{}': {}", utf8ModelPath, _importer.GetErrorString());
        _importer.FreeScene();
        return nullptr;
    }

    _modelPath = modelPath;
    _modelName = Paths::NameAsset(modelPath);
    // The indices of Assimp are only meaningful within a single scene.
    _loadedMeshes.clear();
    _loadedMaterials.clear();
    _nodeCounts.clear();
    return scene;
}

void ModelLoader::_processNode(const aiNode* const node,
                               const aiScene* const scene,
                               entt::entity parentEntity,
                               const aiMatrix4x4& accumulatedTransform) {
    // Accumulate this node's local transform on top of all ancestor transforms.
    aiMatrix4x4 worldTransform{accumulatedTransform * node->mTransformation};

    if (node->mNumMeshes > 0) {
        // The node holds the accumulated transform, and its meshes follow it.
        const std::string name{node->mName.C_Str()};
        const auto nodeEntity{_registry.create()};
        _registry.emplace<Name>(nodeEntity, name);
        _registry.emplace<ModelNode>(nodeEntity, ModelNode{.Model = _modelName, .Node = name, .Occurrence = _nodeCounts[name]++});
        TransformUtils::AddTransform(_registry, nodeEntity, DecomposeMatrixIntoTransform(worldTransform), parentEntity);
        _addMeshes(node, scene, nodeEntity);

        worldTransform = aiMatrix4x4{};
        parentEntity = nodeEntity;
    }

    for(uint32_t i{0}; i < node->mNumChildren; ++i) {
        _processNode(node->mChildren[i], scene, parentEntity, worldTransform);
    }
}

void ModelLoader::_addMeshes(const aiNode* const node, const aiScene* const scene, const entt::entity entity) {
    std::vector<MeshNodeFactory::MeshPart> parts{};
    parts.reserve(node->mNumMeshes);
    for (uint32_t i{0}; i < node->mNumMeshes; ++i) {
        const auto sourceMeshIndex{node->mMeshes[i]};
        const auto* const sourceMesh{scene->mMeshes[sourceMeshIndex]};
        parts.push_back({_loadMesh(sourceMesh, sourceMeshIndex), _loadMaterial(scene, sourceMesh->mMaterialIndex)});
    }
    MeshNodeFactory::AddMeshes(_registry, entity, _assets.Meshes, parts);
    if (const auto hiddenLayers{ReadHiddenLayers(node)}; hiddenLayers.Bits.any()) {
        _registry.emplace_or_replace<HiddenInLayers>(entity, hiddenLayers);
    }
}

Handle<MeshAsset> ModelLoader::_loadMesh(const aiMesh* const sourceMesh, const uint32_t sourceMeshIndex) {
    if (const auto it{_loadedMeshes.find(sourceMeshIndex)}; it != _loadedMeshes.end()) {
        return it->second;
    }

    std::vector<glm::vec3> vertices{};
    std::vector<glm::vec2> textureCoords{};
    std::vector<uint32_t> indices{};
    std::vector<glm::vec3> normals{};

    vertices.reserve(sourceMesh->mNumVertices);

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
        const auto face{sourceMesh->mFaces[i]};
        for(uint32_t j{0}; j < face.mNumIndices; ++j) {
            indices.push_back(face.mIndices[j]);
        }
    }

    const auto mesh{_assets.Meshes.Add({std::move(vertices), std::move(indices), std::move(textureCoords), std::move(normals)})};
    _loadedMeshes.emplace(sourceMeshIndex, mesh);
    return mesh;
}

Handle<Texture> ModelLoader::_loadTexture(const aiScene* const scene, const aiMaterial* const material, const aiTextureType type) {
    aiString textureName{};
    if (material->Get(AI_MATKEY_TEXTURE(type, 0), textureName) != AI_SUCCESS) {
        // Looking for an embedded texture with an empty name would return the first unnamed one.
        return {};
    }
    const auto content{type == aiTextureType_NORMALS ? TextureContent::Data : TextureContent::Color};
    if (const auto* const embeddedTexture{scene->GetEmbeddedTexture(textureName.C_Str())}) {
        return _assets.Textures.LoadEmbedded(_modelPath, textureName.C_Str(), embeddedTexture, content);
    }
    return _assets.Textures.Load(_modelPath.parent_path() / Paths::FromUtf8(textureName.C_Str()), content);
}

Handle<MaterialAsset> ModelLoader::_loadMaterial(const aiScene* const scene, const uint32_t assimpMaterialIndex) {
    if (const auto it{_loadedMaterials.find(assimpMaterialIndex)}; it != _loadedMaterials.end()) {
        return it->second;
    }

    Handle<Texture> textureDiffuse{};
    Handle<Texture> textureSpecular{};
    glm::vec4 diffuseColor{};
    glm::vec3 specularColor{};

    const auto * const aiMaterial{scene->mMaterials[assimpMaterialIndex]};
    if(aiMaterial->GetTextureCount(aiTextureType_DIFFUSE) > 0) [[likely]]{
        textureDiffuse = _loadTexture(scene, aiMaterial, aiTextureType_DIFFUSE);
    } else [[unlikely]] {
        aiColor4D diffuseColor4D{};
        if(aiMaterial->Get(AI_MATKEY_COLOR_DIFFUSE, diffuseColor4D) == AI_SUCCESS) {
            // This part of code is never reached thanks to a bug in Assimp: https://github.com/assimp/assimp/issues/6179?issue=assimp%7Cassimp%7C5543
            diffuseColor = {diffuseColor4D.r, diffuseColor4D.g, diffuseColor4D.b, diffuseColor4D.a};
        } else {
            // No color? You get a full black model :)
            diffuseColor = {0, 0, 0, 1};
            Log::Warning("Material '{}' has neither a diffuse texture nor a diffuse color", aiMaterial->GetName().C_Str());
        }
    }

    if(aiMaterial->GetTextureCount(aiTextureType_SPECULAR) > 0) [[likely]] {
        textureSpecular = _loadTexture(scene, aiMaterial, aiTextureType_SPECULAR);
    } else [[unlikely]] {
        aiColor3D specular{};

        if(aiMaterial->Get(AI_MATKEY_COLOR_SPECULAR, specular) == AI_SUCCESS) {
            specularColor = {specular.r, specular.g, specular.b};
        }
    }

    const auto textureNormal{_loadTexture(scene, aiMaterial, aiTextureType_NORMALS)};

    // What the model says of its sides: doubleSided in glTF. Without it, only the front of its triangles is drawn.
    auto twoSided{0};
    const auto isTwoSided{aiMaterial->Get(AI_MATKEY_TWOSIDED, twoSided) == AI_SUCCESS && twoSided != 0};

    const auto* const diffuse{_assets.Textures.Get(textureDiffuse)};
    const auto hasHoles{diffuse && diffuse->HasHoles()};

    const auto material{_assets.Materials.FindOrAdd({textureDiffuse, textureSpecular, textureNormal, diffuseColor, specularColor, isTwoSided, hasHoles})};
    _loadedMaterials.emplace(assimpMaterialIndex, material);
    return material;
}
