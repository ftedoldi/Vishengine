#include "ModelLoader.h"

#include "AssetStores/Texture.h"
#include "Components/MeshNode.h"
#include "Components/Name.h"
#include "Components/RenderingComponents.h"
#include "Coordinates/StretchedTransform.h"
#include "Core/Log.h"
#include "Core/Factories/MeshNodeFactory.h"
#include "Core/TransformUtils.h"
#include "Platform/Paths.h"

#include "assimp/GltfMaterial.h"
#include "assimp/postprocess.h"
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <map>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

glm::mat4 ToGlm(const aiMatrix4x4& matrix) {
    // The rows of the one are the columns of the other.
    return glm::transpose(glm::mat4{matrix.a1, matrix.a2, matrix.a3, matrix.a4, matrix.b1, matrix.b2, matrix.b3, matrix.b4,
                                    matrix.c1, matrix.c2, matrix.c3, matrix.c4, matrix.d1, matrix.d2, matrix.d3, matrix.d4});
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

// What a glTF file says of the alpha of a material: "OPAQUE", "MASK" or "BLEND". The other formats do not say it.
std::optional<std::string> ReadAlphaMode(const aiMaterial* const material) {
    aiString mode{};
    return material->Get(AI_MATKEY_GLTF_ALPHAMODE, mode) == AI_SUCCESS ? std::optional<std::string>{mode.C_Str()} : std::nullopt;
}

// Whether the alpha of its texture is something else, or nothing.
bool IsOpaque(const aiMaterial* const material) { return ReadAlphaMode(material) == "OPAQUE"; }

// How much a material hides of what is behind, from 0 to 1. Nothing when the model does not ask to blend it.
std::optional<float> ReadOpacity(const aiMaterial* const material) {
    auto opacity{1.f};
    material->Get(AI_MATKEY_OPACITY, opacity);
    const auto mode{ReadAlphaMode(material)};
    return mode == "BLEND" || (!mode && opacity < 1.f) ? std::optional{opacity} : std::nullopt;
}

// A node of a model that has meshes: the ones that have none are folded into it.
struct PlacedNode {
    const aiNode* Node{};

    // The place in the list of the nearest node above it that has meshes too.
    std::optional<std::size_t> Parent{};

    // From its space to the one of the model.
    StretchedTransform InModel{};

    // How many nodes with its name come before it: what ModelNode counts.
    uint32_t Occurrence{};
};

// Adds the nodes from this one down, each after its parent. aroundToModel: from the space around the node to the one of the model.
void AddNodes(const aiNode* const node, const std::optional<std::size_t> parent, const glm::mat4& aroundToModel, std::vector<PlacedNode>& nodes) {
    const auto toModel{aroundToModel * ToGlm(node->mTransformation)};
    auto childrenParent{parent};
    if (node->mNumMeshes > 0) {
        childrenParent = nodes.size();
        nodes.push_back({.Node = node, .Parent = parent, .InModel = StretchedTransform::FromMatrix(toModel)});
    }
    for (uint32_t i{0}; i < node->mNumChildren; ++i) {
        AddNodes(node->mChildren[i], childrenParent, toModel, nodes);
    }
}

std::vector<PlacedNode> FindNodes(const aiScene* const scene) {
    std::vector<PlacedNode> nodes{};
    AddNodes(scene->mRootNode, std::nullopt, glm::mat4{1.f}, nodes);
    ankerl::unordered_dense::map<std::string, uint32_t> counts{};
    for (auto& node : nodes) {
        node.Occurrence = counts[node.Node->mName.C_Str()]++;
    }
    return nodes;
}

void Stretch(RawMeshData& mesh, const glm::mat3& stretch) {
    for (auto& vertex : mesh.Vertices) {
        vertex = stretch * vertex;
    }
    // A normal stays at right angles to the surface: it does not stretch as the surface does. The products also hold for what becomes flat.
    const auto isReflected{glm::determinant(stretch) < 0.f};
    const glm::mat3 products{glm::cross(stretch[1], stretch[2]), glm::cross(stretch[2], stretch[0]), glm::cross(stretch[0], stretch[1])};
    for (auto& normal : mesh.Normals) {
        const auto stretched{products * normal};
        const auto length{glm::length(stretched)};
        normal = length > 0.f ? stretched / (isReflected ? -length : length) : normal;
    }
    // The front of a triangle in a mirror is its back.
    for (auto i{0uz}; isReflected && i + 2 < mesh.Indices.size(); i += 3) {
        std::swap(mesh.Indices[i + 1], mesh.Indices[i + 2]);
    }
}

}

ModelLoader::ModelLoader(entt::registry& registry, AssetLibrary& assets) : _registry{registry}, _assets{assets} {}

bool ModelLoader::ImportModel(const std::filesystem::path& modelPath) {
    const auto* const scene{_read(modelPath)};
    if (!scene) {
        return false;
    }
    const auto nodes{FindNodes(scene)};
    std::vector<entt::entity> entities{};
    entities.reserve(nodes.size());
    for (const auto& [node, parent, inModel, occurrence] : nodes) {
        const std::string name{node->mName.C_Str()};
        const auto entity{_registry.create()};
        _registry.emplace<Name>(entity, name);
        _registry.emplace<ModelNode>(entity, ModelNode{.Model = _modelName, .Node = name, .Occurrence = occurrence});
        // The meshes have what a transform cannot do, so that each is where the file puts it, whatever its parent does to it.
        TransformUtils::AddTransform(_registry, entity, parent ? inModel.Place.RelativeTo(nodes[*parent].InModel.Place) : inModel.Place,
                                     parent ? entities[*parent] : entt::entity{entt::null});
        _addMeshes(node, scene, entity, inModel.Stretch);
        entities.push_back(entity);
    }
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
        const auto nodes{FindNodes(scene)};
        std::map<std::pair<std::string_view, uint32_t>, const PlacedNode*> nodesByName{};
        for (const auto& node : nodes) {
            nodesByName[{node.Node->mName.C_Str(), node.Occurrence}] = &node;
        }
        for (const auto entity : entities) {
            const auto& wanted{_registry.get<const ModelNode>(entity)};
            if (const auto found{nodesByName.find({wanted.Node, wanted.Occurrence})}; found != nodesByName.end()) {
                _addMeshes(found->second->Node, scene, entity, found->second->InModel.Stretch);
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
    return scene;
}

void ModelLoader::_addMeshes(const aiNode* const node, const aiScene* const scene, const entt::entity entity, const glm::mat3& stretch) {
    std::vector<MeshNodeFactory::MeshPart> parts{};
    parts.reserve(node->mNumMeshes);
    for (uint32_t i{0}; i < node->mNumMeshes; ++i) {
        const auto sourceMeshIndex{node->mMeshes[i]};
        const auto* const sourceMesh{scene->mMeshes[sourceMeshIndex]};
        parts.push_back({_loadMesh(sourceMesh, sourceMeshIndex, stretch), _loadMaterial(scene, sourceMesh->mMaterialIndex)});
    }
    MeshNodeFactory::AddMeshes(_registry, entity, _assets.Meshes, parts);
    if (const auto hiddenLayers{ReadHiddenLayers(node)}; hiddenLayers.Bits.any()) {
        _registry.emplace_or_replace<HiddenInLayers>(entity, hiddenLayers);
    }
}

Handle<MeshAsset> ModelLoader::_loadMesh(const aiMesh* const sourceMesh, const uint32_t sourceMeshIndex, const glm::mat3& stretch) {
    auto& loaded{_loadedMeshes[sourceMeshIndex]};
    if (const auto found{std::ranges::find_if(loaded, [&](const StretchedMesh& mesh) { return AreSameStretch(mesh.Stretch, stretch); })}; found != loaded.end()) {
        return found->Mesh;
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

    RawMeshData mesh{std::move(vertices), std::move(indices), std::move(textureCoords), std::move(normals)};
    if (stretch != glm::mat3{1.f}) {
        Stretch(mesh, stretch);
    }
    return loaded.emplace_back(stretch, _assets.Meshes.Add(std::move(mesh))).Mesh;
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
    const auto alpha{diffuse && !IsOpaque(aiMaterial) ? diffuse->GetAlpha() : TextureAlpha{}};
    const auto opacity{ReadOpacity(aiMaterial)};
    // Many models ask to blend whatever has an alpha: what is solid but for its holes hides what is behind better, and costs less.
    const auto isBlended{opacity.has_value() && (*opacity < 1.f || alpha.IsTranslucent)};

    const auto material{_assets.Materials.FindOrAdd({.TextureDiffuse = textureDiffuse,
                                                     .TextureSpecular = textureSpecular,
                                                     .TextureNormal = textureNormal,
                                                     .ColorDiffuse = diffuseColor,
                                                     .ColorSpecular = specularColor,
                                                     .IsTwoSided = isTwoSided,
                                                     .HasHoles = alpha.HasHoles,
                                                     .IsBlended = isBlended,
                                                     // It is the alpha of the color too, which is read when there is no texture.
                                                     .Opacity = isBlended && textureDiffuse ? *opacity : 1.f})};
    _loadedMaterials.emplace(assimpMaterialIndex, material);
    return material;
}
