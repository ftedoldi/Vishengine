#include "AssetStores/AssetLibrary.h"
#include "AssetStores/Handle.h"
#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MeshAsset.h"
#include "AssetStores/Texture.h"
#include "Coordinates/Transform.h"
#include "Core/Log.h"
#include "DataStructures/Box.h"
#include "Support/GlmTesting.h"
#include "Support/GpuTest.h"
#include "Support/LogTesting.h"
#include "Support/TempDirectory.h"
#include "Support/TestAssets.h"

#include "Components/BoundingBox.h"
#include "Components/Mesh.h"
#include "Components/Material.h"
#include "Components/MeshNode.h"
#include "Components/ModelNode.h"
#include "Components/Name.h"
#include "Components/Relationship.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Core/EntityUtils.h"
#include "Core/ModelLoader.h"
#include "Core/TransformUtils.h"
#include "Platform/Paths.h"
#include "Systems/TransformSystem.h"

#include <entt/entt.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>
#include <gmock/gmock.h>

#include <algorithm>
#include <filesystem>
#include <iterator>
#include <memory>
#include <set>
#include <string>

using TestAssets::Color;
using TestAssets::GltfQuads;
using testing::IsEmpty;
using testing::UnorderedElementsAre;

namespace {

class ModelLoaderTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Log::Clear();
        Assets = std::make_unique<AssetLibrary>(Registry, Device());
        Loader = std::make_unique<ModelLoader>(Registry, *Assets);
    }

    bool Import(const GltfQuads& model) { return Loader->ImportModel(Directory.Write("model.gltf", model.ToJson()).string()); }

    entt::entity Find(const std::string_view name) {
        for (const auto entity : Registry.view<Name>()) {
            if (Registry.get<Name>(entity).Value == name) {
                return entity;
            }
        }
        ADD_FAILURE() << "there is no entity named " << name;
        return entt::null;
    }

    const Transform& Relative(const std::string_view name) { return Registry.get<RelativeTransform>(Find(name)).Value; }

    const std::vector<entt::entity>& MeshesOf(const std::string_view name) { return Registry.get<MeshNode>(Find(name)).Meshes; }

    Handle<MeshAsset> MeshOf(const std::string_view name) { return Registry.get<Mesh>(MeshesOf(name).front()).Value; }

    const MaterialAsset& MaterialOf(const entt::entity mesh) { return *Assets->Materials.Get(Registry.get<Material>(mesh).Value); }

    const MaterialAsset& MaterialOf(const std::string_view name) { return MaterialOf(MeshesOf(name).front()); }

    const Texture* TextureOf(const std::string_view name) { return Assets->Textures.Get(MaterialOf(name).TextureDiffuse); }

    static std::string ImageFile() { return TestAssets::MakeBmp(1, 2, {Color{255, 0, 0, 255}, Color{0, 0, 255, 255}}, true); }

    entt::registry Registry{};
    TempDirectory Directory{};
    std::unique_ptr<AssetLibrary> Assets{};
    std::unique_ptr<ModelLoader> Loader{};
};

constexpr const char* TexturedMaterial{R"({"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}})"};

}

// ---------------------------------------------------------------------------------------------------------------------
// The default scene
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class DefaultSceneTest : public ModelLoaderTest {
protected:
    void SetUp() override {
        ModelLoaderTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        ASSERT_TRUE(Loader->ImportModel((Paths::GetAssetsDirectory() / "Default" / "DefaultScene.gltf").string()));
    }
};

}

TEST_F(DefaultSceneTest, LoadsWithoutProblems) {
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
    EXPECT_THAT(LogTesting::Messages(LogLevel::Warning), IsEmpty());
}

TEST_F(DefaultSceneTest, HasTheExpectedObjects) {
    std::vector<std::string> names{};
    for (const auto entity : Registry.view<Name>()) {
        names.push_back(Registry.get<Name>(entity).Value);
    }
    EXPECT_THAT(names, UnorderedElementsAre("Ground", "Cube", "Pillar", "SmallCube", "FloatingBox"));
}

TEST_F(DefaultSceneTest, NodesHaveEverythingTheSystemsNeed) {
    for (const auto entity : Registry.view<Name>()) {
        EXPECT_TRUE((Registry.all_of<MeshNode, Relationship, RelativeTransform, WorldTransform, TransformDirtyFlag, BoundingBox>(entity)));
        for (const auto mesh : Registry.get<MeshNode>(entity).Meshes) {
            ASSERT_TRUE(Registry.all_of<MeshOwner>(mesh));
            EXPECT_EQ(Registry.get<MeshOwner>(mesh).Node, entity);
            EXPECT_TRUE((Registry.all_of<Mesh, Material, WorldTransform>(mesh)));
            EXPECT_FALSE((Registry.any_of<Relationship, RelativeTransform>(mesh))) << "meshes are not part of the hierarchy";
        }
    }
}

TEST_F(DefaultSceneTest, TransformsBoundsAndGeometry) {
    EXPECT_VEC3_NEAR(Relative("Cube").Position, glm::vec3(0.f, -0.5f, -10.f), 1e-5f);
    EXPECT_VEC3_NEAR(Relative("Cube").Scale, glm::vec3(1.f), 1e-6f);
    const auto& box{Registry.get<BoundingBox>(Find("Cube")).Box};
    EXPECT_VEC3_NEAR(box.Min, glm::vec3{-1.f}, 1e-5f);
    EXPECT_VEC3_NEAR(box.Max, glm::vec3{1.f}, 1e-5f);
    EXPECT_EQ(Assets->Meshes.Get(MeshOf("Cube"))->IndexCount, 36u);
}

TEST_F(DefaultSceneTest, MaterialColors) {
    const auto& material{MaterialOf("Cube")};
    // Shown as (0.8, 0.2, 0.2): the colors of a glTF file are linear.
    EXPECT_VEC3_NEAR(glm::vec3(material.ColorDiffuse), glm::vec3(0.6038f, 0.0331f, 0.0331f), 1e-4f);
    EXPECT_FLOAT_EQ(material.ColorDiffuse.a, 1.f);
    EXPECT_FALSE(material.TextureDiffuse);
}

// ---------------------------------------------------------------------------------------------------------------------
// Errors
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(ModelLoaderTest, AMissingFileIsReported) {
    EXPECT_FALSE(Loader->ImportModel((Directory.Path() / "missing.obj").string()));
    EXPECT_TRUE(LogTesting::HasMessage(LogLevel::Error, "missing.obj"));
    EXPECT_TRUE(Registry.view<MeshNode>().empty());
}

TEST_F(ModelLoaderTest, ACorruptedFileIsReported) {
    EXPECT_FALSE(Loader->ImportModel(Directory.Write("broken.gltf", "{ this is not json").string()));
    EXPECT_FALSE(LogTesting::Messages(LogLevel::Error).empty());
    EXPECT_TRUE(Registry.view<MeshNode>().empty());
}

TEST_F(ModelLoaderTest, AnUnsupportedFormatIsReported) {
    EXPECT_FALSE(Loader->ImportModel(Directory.Write("model.xyz", "text").string()));
    EXPECT_FALSE(LogTesting::Messages(LogLevel::Error).empty());
}

TEST_F(ModelLoaderTest, CanLoadAfterAFailure) {
    ASSERT_FALSE(Loader->ImportModel("missing.obj"));
    EXPECT_TRUE(Import({.Nodes = R"({"name": "Quad", "mesh": 0})"}));
    EXPECT_TRUE(Registry.valid(Find("Quad")));
}

// ---------------------------------------------------------------------------------------------------------------------
// Hierarchy
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(ModelLoaderTest, KeepsTheHierarchyOfMeshNodes) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Parent", "mesh": 0, "translation": [1, 0, 0], "children": [1, 2]},
                                    {"name": "ChildA", "mesh": 0, "translation": [0, 2, 0]},
                                    {"name": "ChildB", "mesh": 0, "translation": [0, 3, 0]})"}));
    const auto parent{Find("Parent")};
    EXPECT_TRUE(Registry.get<Relationship>(parent).Parent == entt::null);
    EXPECT_THAT(Registry.get<Relationship>(parent).Children, UnorderedElementsAre(Find("ChildA"), Find("ChildB")));
    EXPECT_EQ(Registry.get<Relationship>(Find("ChildA")).Parent, parent);
    EXPECT_VEC3_NEAR(Relative("ChildA").Position, glm::vec3(0.f, 2.f, 0.f), 1e-5f);
}

TEST_F(ModelLoaderTest, NodesWithoutMeshesAreFoldedIntoTheirDescendants) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Group", "translation": [10, 0, 0], "scale": [2, 2, 2], "children": [1]},
                                    {"name": "Quad", "mesh": 0, "translation": [0, 1, 0]})"}));
    EXPECT_TRUE(Registry.get<Relationship>(Find("Quad")).Parent == entt::null);
    EXPECT_VEC3_NEAR(Relative("Quad").Position, glm::vec3(10.f, 2.f, 0.f), 1e-4f);
    EXPECT_VEC3_NEAR(Relative("Quad").Scale, glm::vec3(2.f), 1e-4f);
    EXPECT_EQ(Registry.view<Name>().size(), 1u);
}

TEST_F(ModelLoaderTest, AGroupBetweenTwoMeshNodesIsSkipped) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Outer", "mesh": 0, "translation": [1, 0, 0], "children": [1]},
                                    {"name": "Group", "translation": [0, 5, 0], "children": [2]},
                                    {"name": "Inner", "mesh": 0, "translation": [0, 0, 7]})"}));
    EXPECT_EQ(Registry.get<Relationship>(Find("Inner")).Parent, Find("Outer"));
    EXPECT_VEC3_NEAR(Relative("Inner").Position, glm::vec3(0.f, 5.f, 7.f), 1e-5f);

    TransformSystem{}.Init(Registry);
    EXPECT_VEC3_NEAR(Registry.get<WorldTransform>(Find("Inner")).Value.Position, glm::vec3(1.f, 5.f, 7.f), 1e-5f);
}

TEST_F(ModelLoaderTest, ImportsRotations) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Quad", "mesh": 0, "rotation": [0, 0.70710678, 0, 0.70710678]})"}));
    EXPECT_ROTATION_NEAR(Relative("Quad").Rotation, glm::angleAxis(glm::radians(90.f), glm::vec3(0.f, 1.f, 0.f)), 1e-4f);
}

TEST_F(ModelLoaderTest, ANodeWithANonUniformScaleIsAsLargeAsInItsFile) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Plain", "mesh": 0}, {"name": "Not uniform", "mesh": 0, "scale": [1, 2, 3]},
                                    {"name": "Twice as large", "mesh": 0, "scale": [2, 4, 6]}, {"name": "Large", "mesh": 0, "scale": [2, 2, 2]})",
                        .RootNodes = "0, 1, 2, 3"}));
    EXPECT_VEC3_NEAR(Relative("Not uniform").Scale, glm::vec3(1.f, 2.f, 3.f), 1e-4f);
    const auto plain{Assets->Meshes.Read(MeshOf("Plain"))};
    const auto scaled{Assets->Meshes.Read(MeshOf("Not uniform"))};
    ASSERT_EQ(scaled.Vertices.size(), plain.Vertices.size());
    for (auto i{0uz}; i < plain.Vertices.size(); ++i) {
        EXPECT_VEC3_NEAR(Relative("Not uniform").TransformPosition(scaled.Vertices[i]), plain.Vertices[i] * glm::vec3(1.f, 2.f, 3.f), 1e-4f);
    }
    for (const auto* const name : {"Not uniform", "Twice as large", "Large"}) {
        EXPECT_EQ(MeshOf(name), MeshOf("Plain")) << name;
    }
}

TEST_F(ModelLoaderTest, WhatIsUnderANonUniformScaleIsScaledToo) {
    // Turned by 90 degrees around Z: its X is the Y of the parent, which is three times as long.
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Parent", "mesh": 0, "scale": [1, 3, 1], "children": [1]},
                                    {"name": "Child", "mesh": 0, "translation": [0, 2, 0], "rotation": [0, 0, 0.70710678, 0.70710678]})"}));
    TransformSystem{}.Init(Registry);
    const auto place{[&](const std::string& name, const glm::vec3 vertex) { return Registry.get<WorldTransform>(Find(name)).Value.TransformPosition(vertex); }};
    const auto child{Assets->Meshes.Read(MeshOf("Child"))};
    EXPECT_VEC3_NEAR(place("Child", glm::vec3(0.f)), glm::vec3(0.f, 6.f, 0.f), 1e-4f);
    // The quad goes from -1 to 1 along X and Y.
    const Box box{[&] {
        std::vector<glm::vec3> vertices{};
        std::ranges::transform(child.Vertices, std::back_inserter(vertices), [&](const glm::vec3 vertex) { return place("Child", vertex); });
        return vertices;
    }()};
    EXPECT_NEAR(box.GetSize().y / box.GetSize().x, 3.f, 1e-3f);
}

// No transform skews: what is turned under a non-uniform scale has the skew in its mesh.
TEST_F(ModelLoaderTest, ASkewedNodeHasTheSkewInItsMesh) {
    // Turned by 45 degrees around X, so that the quad and its normal are both skewed.
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Parent", "mesh": 0, "scale": [1, 3, 1], "children": [1]},
                                    {"name": "Child", "mesh": 0, "rotation": [0.38268343, 0, 0, 0.92387953]})"}));
    TransformSystem{}.Init(Registry);
    const auto matrix{glm::scale(glm::mat4{1.f}, glm::vec3{1.f, 3.f, 1.f}) * glm::rotate(glm::mat4{1.f}, glm::radians(45.f), glm::vec3{1.f, 0.f, 0.f})};
    const auto& world{Registry.get<WorldTransform>(Find("Child")).Value};
    // The parent is not skewed: it has the mesh of the file.
    const auto plain{Assets->Meshes.Read(MeshOf("Parent"))};
    const auto skewed{Assets->Meshes.Read(MeshOf("Child"))};
    ASSERT_NE(MeshOf("Child"), MeshOf("Parent"));
    ASSERT_EQ(skewed.Vertices.size(), plain.Vertices.size());
    for (auto i{0uz}; i < plain.Vertices.size(); ++i) {
        EXPECT_VEC3_NEAR(world.TransformPosition(skewed.Vertices[i]), glm::vec3(matrix * glm::vec4(plain.Vertices[i], 1.f)), 1e-4f);
        const auto expected{glm::normalize(glm::inverseTranspose(glm::mat3{matrix}) * plain.Normals[i])};
        EXPECT_VEC3_NEAR(glm::normalize(world.Rotation * (skewed.Normals[i] / world.Scale)), expected, 1e-4f);
    }
}

TEST_F(ModelLoaderTest, AMirroredNodeKeepsItsFrontOutside) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Plain", "mesh": 0}, {"name": "Mirrored", "mesh": 0, "scale": [-1, 1, 1]})", .RootNodes = "0, 1"}));
    const auto plain{Assets->Meshes.Read(MeshOf("Plain"))};
    const auto mirrored{Assets->Meshes.Read(MeshOf("Mirrored"))};
    const auto transform{Relative("Mirrored")};
    EXPECT_TRUE(glm::all(glm::greaterThan(transform.Scale, glm::vec3{0.f})));
    ASSERT_EQ(mirrored.Vertices.size(), plain.Vertices.size());
    for (auto i{0uz}; i < plain.Vertices.size(); ++i) {
        EXPECT_VEC3_NEAR(transform.TransformPosition(mirrored.Vertices[i]), plain.Vertices[i] * glm::vec3(-1.f, 1.f, 1.f), 1e-5f);
        EXPECT_VEC3_NEAR(transform.Rotation * mirrored.Normals[i], plain.Normals[i] * glm::vec3(-1.f, 1.f, 1.f), 1e-5f);
    }
    // The triangles still face where their normals point.
    for (auto i{0uz}; i < mirrored.Indices.size(); i += 3) {
        const auto corner{[&](const std::size_t which) { return mirrored.Vertices[mirrored.Indices[i + which]]; }};
        EXPECT_GT(glm::dot(glm::cross(corner(1) - corner(0), corner(2) - corner(0)), mirrored.Normals[mirrored.Indices[i]]), 0.f);
    }
}

TEST_F(ModelLoaderTest, ReadsTheLayersANodeIsHiddenInFromItsExtras) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Ground", "mesh": 0, "extras": {"HiddenInLayers": "DebugFrustumIntersections, ShadowCasters"}},
                                    {"name": "Tree", "mesh": 0})",
                        .RootNodes = "0, 1"}));
    const auto* const hidden{Registry.try_get<HiddenInLayers>(Find("Ground"))};
    ASSERT_NE(hidden, nullptr);
    EXPECT_TRUE(hidden->Layers.Contains(RenderLayer::DebugFrustumIntersections));
    EXPECT_TRUE(hidden->Layers.Contains(RenderLayer::ShadowCasters));
    EXPECT_FALSE(hidden->Layers.Contains(RenderLayer::SceneMeshes));
    EXPECT_FALSE(Registry.all_of<HiddenInLayers>(Find("Tree")));
}

TEST_F(ModelLoaderTest, ALayerThatDoesNotExistIsReported) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Ground", "mesh": 0, "extras": {"HiddenInLayers": "Shadows"}})"}));
    EXPECT_FALSE(Registry.all_of<HiddenInLayers>(Find("Ground")));
    EXPECT_TRUE(LogTesting::HasMessage(LogLevel::Warning, "Shadows"));
}

// ---------------------------------------------------------------------------------------------------------------------
// Meshes
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(ModelLoaderTest, NodesSharingAMeshAreInstances) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "A", "mesh": 0}, {"name": "B", "mesh": 0}, {"name": "C", "mesh": 1})",
                        .RootNodes = "0, 1, 2",
                        .Meshes = {{0}, {0}}}));
    EXPECT_EQ(MeshOf("A"), MeshOf("B"));
    EXPECT_NE(MeshOf("A"), MeshOf("C"));
    EXPECT_NE(MeshesOf("A").front(), MeshesOf("B").front());
}

TEST_F(ModelLoaderTest, DestroyingAnInstanceKeepsTheSharedMesh) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "A", "mesh": 0}, {"name": "B", "mesh": 0})", .RootNodes = "0, 1"}));
    const auto meshID{MeshOf("A")};
    const auto meshA{MeshesOf("A").front()};
    const auto meshB{MeshesOf("B").front()};
    Registry.destroy(meshA);
    EXPECT_NE(Assets->Meshes.Get(meshID), nullptr);
    Registry.destroy(meshB);
    EXPECT_EQ(Assets->Meshes.Get(meshID), nullptr);
}

TEST_F(ModelLoaderTest, AMeshWithSeveralMaterialsIsSplit) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Quads", "mesh": 0})",
                        .Meshes = {{0, 1}},
                        .Materials = R"({"pbrMetallicRoughness": {"baseColorFactor": [1, 0, 0, 1]}},
                                        {"pbrMetallicRoughness": {"baseColorFactor": [0, 1, 0, 1]}})"}));
    ASSERT_EQ(MeshesOf("Quads").size(), 2u);
    std::vector<glm::vec3> colors{};
    for (const auto mesh : MeshesOf("Quads")) {
        colors.emplace_back(MaterialOf(mesh).ColorDiffuse);
    }
    EXPECT_THAT(colors, UnorderedElementsAre(glm::vec3(1.f, 0.f, 0.f), glm::vec3(0.f, 1.f, 0.f)));
}

TEST_F(ModelLoaderTest, ImportingTwiceAddsASecondCopy) {
    const GltfQuads model{.Nodes = R"({"name": "Quad", "mesh": 0})"};
    ASSERT_TRUE(Import(model));
    ASSERT_TRUE(Import(model));
    EXPECT_EQ(Registry.view<Name>().size(), 2u);
    std::set<Handle<MeshAsset>> meshIds{};
    for (const auto mesh : Registry.view<Mesh>()) {
        meshIds.insert(Registry.get<Mesh>(mesh).Value);
    }
    EXPECT_EQ(meshIds.size(), 2u) << "mesh indices of different files must not be mixed up";
}

TEST_F(ModelLoaderTest, LoadsObjFiles) {
    const auto path{Directory.Write("triangle.obj", "o Triangle\nv 0 0 0\nv 4 0 0\nv 0 2 0\nf 1 2 3\n")};
    ASSERT_TRUE(Loader->ImportModel(path.string()));
    const auto view{Registry.view<MeshNode>()};
    ASSERT_EQ(view.size(), 1u);
    EXPECT_VEC3_NEAR(Registry.get<BoundingBox>(view.front()).Box.Max, glm::vec3(4.f, 2.f, 0.f), 1e-5f);
    const auto mesh{Registry.get<MeshNode>(view.front()).Meshes.front()};
    EXPECT_EQ(Assets->Meshes.Get(Registry.get<Mesh>(mesh).Value)->IndexCount, 3u);
}

TEST_F(ModelLoaderTest, PolygonsAreTriangulated) {
    const auto path{Directory.Write("square.obj", "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nf 1 2 3 4\n")};
    ASSERT_TRUE(Loader->ImportModel(path.string()));
    const auto mesh{Registry.view<Mesh>().front()};
    EXPECT_EQ(Assets->Meshes.Get(Registry.get<Mesh>(mesh).Value)->IndexCount, 6u);
}

TEST_F(ModelLoaderTest, MissingNormalsAndTextureCoordinatesGetDefaults) {
    const auto path{Directory.Write("triangle.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n")};
    ASSERT_TRUE(Loader->ImportModel(path.string()));
    const auto geometry{Assets->Meshes.Read(Registry.get<Mesh>(Registry.view<Mesh>().front()).Value)};
    EXPECT_THAT(geometry.TextureCoords, testing::Each(glm::vec2(0.f, 0.f)));
    EXPECT_THAT(geometry.Normals, testing::Each(glm::vec3(0.f, 1.f, 0.f)));
}

// ---------------------------------------------------------------------------------------------------------------------
// Textures
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(ModelLoaderTest, LoadsTexturesNextToTheModel) {
    Directory.Write("image.bmp", ImageFile());
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Quad", "mesh": 0})", .Materials = TexturedMaterial, .ImageUri = "image.bmp"}));
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
    ASSERT_NE(TextureOf("Quad"), nullptr);
    EXPECT_EQ(TextureOf("Quad")->GetImage().GetHeight(), 2u);
}

TEST_F(ModelLoaderTest, LoadsEmbeddedTextures) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Quad", "mesh": 0})",
                        .Materials = TexturedMaterial,
                        .ImageUri = "data:image/bmp;base64," + TestAssets::Base64(ImageFile())}));
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
    ASSERT_NE(TextureOf("Quad"), nullptr);
    EXPECT_EQ(TextureOf("Quad")->GetImage().GetHeight(), 2u);
}

TEST_F(ModelLoaderTest, TexturesAreSharedBetweenMaterials) {
    Directory.Write("image.bmp", ImageFile());
    ASSERT_TRUE(Import({.Nodes = R"({"name": "A", "mesh": 0}, {"name": "B", "mesh": 1})",
                        .RootNodes = "0, 1",
                        .Meshes = {{0}, {1}},
                        .Materials = R"({"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}},
                                        {"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "roughnessFactor": 0.2}})",
                        .ImageUri = "image.bmp"}));
    EXPECT_EQ(TextureOf("A"), TextureOf("B"));
}

TEST_F(ModelLoaderTest, TexturesAreSharedBetweenImports) {
    Directory.Write("image.bmp", ImageFile());
    const GltfQuads model{.Nodes = R"({"name": "Quad", "mesh": 0})", .Materials = TexturedMaterial, .ImageUri = "image.bmp"};
    const auto path{Directory.Write("model.gltf", model.ToJson())};
    ASSERT_TRUE(Loader->ImportModel(path));
    // A loader for every import, as the engine does.
    ASSERT_TRUE((ModelLoader{Registry, *Assets}.ImportModel(path)));
    EXPECT_EQ(Assets->Textures.GetCount(), 1u);
}

TEST_F(ModelLoaderTest, EmbeddedTexturesAreSharedBetweenImportsOfTheSameModel) {
    const auto makeModel{[this](const std::string& image) {
        return GltfQuads{.Nodes = R"({"name": "Quad", "mesh": 0})", .Materials = TexturedMaterial, .ImageUri = "data:image/bmp;base64," + TestAssets::Base64(image)}.ToJson();
    }};
    const auto path{Directory.Write("model.gltf", makeModel(ImageFile()))};
    ASSERT_TRUE((ModelLoader{Registry, *Assets}.ImportModel(path)));
    ASSERT_TRUE((ModelLoader{Registry, *Assets}.ImportModel(path)));
    EXPECT_EQ(Assets->Textures.GetCount(), 1u);
    // The image of another model can have the same name.
    const auto other{Directory.Write("other.gltf", makeModel(TestAssets::MakeBmp(1, 1, {Color{0, 255, 0, 255}}, true)))};
    ASSERT_TRUE((ModelLoader{Registry, *Assets}.ImportModel(other)));
    EXPECT_EQ(Assets->Textures.GetCount(), 2u);
}

TEST_F(ModelLoaderTest, IdenticalMaterialsAreShared) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "A", "mesh": 0}, {"name": "B", "mesh": 1})",
                        .RootNodes = "0, 1",
                        .Meshes = {{0}, {1}},
                        .Materials = R"({"pbrMetallicRoughness": {"baseColorFactor": [1, 0, 0, 1]}}, {"pbrMetallicRoughness": {"baseColorFactor": [1, 0, 0, 1]}})"}));
    EXPECT_EQ(Assets->Materials.GetCount(), 1u);
    EXPECT_EQ(Registry.get<Material>(MeshesOf("A").front()).Value, Registry.get<Material>(MeshesOf("B").front()).Value);
}

TEST_F(ModelLoaderTest, DeletingAModelReleasesEverything) {
    Directory.Write("image.bmp", ImageFile());
    const GltfQuads model{.Nodes = R"({"name": "Quad", "mesh": 0})", .Materials = TexturedMaterial, .ImageUri = "image.bmp"};
    ASSERT_TRUE(Import(model));
    ASSERT_TRUE(Import(model));
    const std::vector<entt::entity> nodes{Registry.view<MeshNode>().begin(), Registry.view<MeshNode>().end()};
    ASSERT_EQ(nodes.size(), 2u);

    EntityUtils::DestroyHierarchy(Registry, nodes[0]);
    EXPECT_EQ(Assets->Materials.GetCount(), 1u) << "still used by the other model";
    EXPECT_EQ(Assets->Textures.GetCount(), 1u);

    EntityUtils::DestroyHierarchy(Registry, nodes[1]);
    EXPECT_EQ(Assets->Meshes.GetCount(), 0u);
    EXPECT_EQ(Assets->Materials.GetCount(), 0u);
    EXPECT_EQ(Assets->Textures.GetCount(), 0u);

    // It can be loaded again.
    ASSERT_TRUE(Import(model));
    EXPECT_FALSE(TextureOf("Quad")->IsEmpty());
}

TEST_F(ModelLoaderTest, AMissingTextureDoesNotPreventLoading) {
    EXPECT_TRUE(Import({.Nodes = R"({"name": "Quad", "mesh": 0})", .Materials = TexturedMaterial, .ImageUri = "missing.png"}));
    EXPECT_TRUE(LogTesting::HasMessage(LogLevel::Error, "Failed to load a texture"));
    EXPECT_TRUE(Registry.valid(Find("Quad")));
}

TEST_F(ModelLoaderTest, MaterialsWithoutTexturesUseTheirColor) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Quad", "mesh": 0})",
                        .Materials = R"({"pbrMetallicRoughness": {"baseColorFactor": [0.25, 0.5, 0.75, 0.5]}})"}));
    const auto& material{MaterialOf("Quad")};
    EXPECT_VEC3_NEAR(glm::vec3(material.ColorDiffuse), glm::vec3(0.25f, 0.5f, 0.75f), 1e-5f);
    EXPECT_FLOAT_EQ(material.ColorDiffuse.a, 0.5f);
    EXPECT_FALSE(material.TextureDiffuse);
    EXPECT_FALSE(material.TextureSpecular);
    EXPECT_FALSE(material.TextureNormal);
}

TEST_F(ModelLoaderTest, AMaterialIsBlendedWhenTheModelSaysSo) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Glass", "mesh": 0}, {"name": "Wall", "mesh": 1}, {"name": "Solid", "mesh": 2})",
                        .RootNodes = "0, 1, 2",
                        .Meshes = {{0}, {1}, {2}},
                        .Materials = R"({"pbrMetallicRoughness": {"baseColorFactor": [0.25, 0.5, 0.75, 0.4]}, "alphaMode": "BLEND"},
                                         {"pbrMetallicRoughness": {"baseColorFactor": [0.25, 0.5, 0.75, 0.5]}},
                                         {"pbrMetallicRoughness": {"baseColorFactor": [1, 0.5, 0.75, 1]}, "alphaMode": "BLEND"})"}));
    EXPECT_TRUE(MaterialOf("Glass").IsBlended);
    EXPECT_FLOAT_EQ(MaterialOf("Glass").ColorDiffuse.a, 0.4f);
    EXPECT_FLOAT_EQ(MaterialOf("Glass").Opacity, 1.f) << "it is in the color already";
    EXPECT_FALSE(MaterialOf("Wall").IsBlended) << "its alpha does not count, when the model says nothing";
    EXPECT_FALSE(MaterialOf("Solid").IsBlended) << "nothing is seen through it";
}

TEST_F(ModelLoaderTest, ATextureIsBlendedOnlyIfMuchOfItIsTranslucent) {
    constexpr const char* blended{R"({"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}, "alphaMode": "BLEND"})"};
    const auto import{[&](const std::vector<Color>& texels, const char* const material) -> MaterialAsset {
        Registry.clear();
        Directory.Write("image.bmp", TestAssets::MakeBmp(4, 4, texels, true));
        EXPECT_TRUE(Import({.Nodes = R"({"name": "Quad", "mesh": 0})", .Materials = material, .ImageUri = "image.bmp"}));
        return MaterialOf("Quad");
    }};
    // A leaf: half of it is cut out, and its edge is in between.
    std::vector<Color> leaf(16, Color{0, 255, 0, 255});
    std::fill_n(leaf.begin(), 8, Color{0, 0, 0, 0});
    leaf[8].a = leaf[9].a = 128;
    EXPECT_FALSE(import(leaf, blended).IsBlended);
    EXPECT_TRUE(import(leaf, blended).IsMasked);

    EXPECT_FALSE(import(leaf, TexturedMaterial).IsMasked) << "an opaque material: its alpha is not one";
    EXPECT_TRUE(import(leaf, R"({"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}, "alphaMode": "MASK"})").IsMasked);

    const std::vector glass(16, Color{0, 0, 255, 100});
    EXPECT_TRUE(import(glass, blended).IsBlended);
    EXPECT_FLOAT_EQ(import(glass, blended).Opacity, 1.f);
    EXPECT_FALSE(import(glass, TexturedMaterial).IsBlended) << "the model does not ask for it";
    const auto faint{import(std::vector(16, Color{0, 0, 255, 255}),
                            R"({"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "baseColorFactor": [1, 1, 1, 0.5]}, "alphaMode": "BLEND"})")};
    EXPECT_TRUE(faint.IsBlended);
    EXPECT_FLOAT_EQ(faint.Opacity, 0.5f);
}

TEST_F(ModelLoaderTest, AMaterialIsSeenFromBothSidesWhenTheModelSaysSo) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Sheet", "mesh": 0}, {"name": "Wall", "mesh": 1})",
                        .RootNodes = "0, 1",
                        .Meshes = {{0}, {1}},
                        .Materials = R"({"pbrMetallicRoughness": {"baseColorFactor": [0.25, 0.5, 0.75, 1]}, "doubleSided": true},
                                         {"pbrMetallicRoughness": {"baseColorFactor": [0.25, 0.5, 0.75, 1]}})"}));
    EXPECT_TRUE(MaterialOf("Sheet").IsTwoSided);
    EXPECT_FALSE(MaterialOf("Wall").IsTwoSided) << "only its front, when the model says nothing";
    // The same but for their sides: two materials.
    EXPECT_EQ(Assets->Materials.GetCount(), 2u);
}

TEST_F(ModelLoaderTest, MaterialsWithoutNormalMapHaveNoNormalTexture) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Quad", "mesh": 0})",
                        .Materials = TexturedMaterial,
                        .ImageUri = "data:image/bmp;base64," + TestAssets::Base64(ImageFile())}));
    EXPECT_FALSE(MaterialOf("Quad").TextureNormal);
}

TEST_F(ModelLoaderTest, FileAndEmbeddedTexturesHaveTheSameOrientation) {
    Directory.Write("image.bmp", ImageFile());
    ASSERT_TRUE(Import({.Nodes = R"({"name": "File", "mesh": 0})", .Materials = TexturedMaterial, .ImageUri = "image.bmp"}));
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Embedded", "mesh": 0})",
                        .Materials = TexturedMaterial,
                        .ImageUri = "data:image/bmp;base64," + TestAssets::Base64(ImageFile())}));
    EXPECT_EQ(ReadTexels(TextureOf("File")->GetImage()), ReadTexels(TextureOf("Embedded")->GetImage()));
}

TEST_F(ModelLoaderTest, LoadsModelsAndTexturesWithUnicodeNames) {
    const std::filesystem::path folder{u8"citt\u00E0 \u30E2\u30C7\u30EB"};
    Directory.Write(folder / std::filesystem::path{u8"\u753B\u50CF.bmp"}, ImageFile());
    const GltfQuads model{.Nodes = R"({"name": "Quad", "mesh": 0})", .Materials = TexturedMaterial, .ImageUri = "\xE7\x94\xBB\xE5\x83\x8F.bmp"};
    ASSERT_TRUE(Loader->ImportModel(Directory.Write(folder / std::filesystem::path{u8"\u30E2\u30C7\u30EB.gltf"}, model.ToJson())));
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
    ASSERT_NE(TextureOf("Quad"), nullptr);
    EXPECT_FALSE(TextureOf("Quad")->IsEmpty());
}

TEST_F(ModelLoaderTest, AMissingFileWithAUnicodeNameIsReported) {
    EXPECT_FALSE(Loader->ImportModel(Directory.Path() / std::filesystem::path{u8"\u30E2\u30C7\u30EB.obj"}));
    EXPECT_FALSE(LogTesting::Messages(LogLevel::Error).empty());
}

// ---------------------------------------------------------------------------------------------------------------------
// The meshes of an entity that comes from a scene file. See Docs/Serialization.md.
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class MissingMeshesTest : public ModelLoaderTest {
protected:
    // An entity as the reading of a scene makes it: it only says which node it shows.
    entt::entity MakeEntityOf(const ModelNode& node) {
        const auto entity{Registry.create()};
        Registry.emplace<ModelNode>(entity, node);
        TransformUtils::AddTransform(Registry, entity, Transform{glm::vec3{1.f, 2.f, 3.f}});
        return entity;
    }

    static constexpr const char* TwoColors{R"({"pbrMetallicRoughness": {"baseColorFactor": [1, 0, 0, 1]}},
                                              {"pbrMetallicRoughness": {"baseColorFactor": [0, 1, 0, 1]}})"};
};

}

TEST_F(MissingMeshesTest, AnImportedNodeSaysWhereItsMeshesComeFrom) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Quad", "mesh": 0})"}));
    const auto& node{Registry.get<ModelNode>(Find("Quad"))};
    EXPECT_EQ(node.Model, Paths::NameAsset(Directory.Path() / "model.gltf"));
    EXPECT_EQ(node.Node, "Quad");
    EXPECT_EQ(node.Occurrence, 0u);
}

TEST_F(MissingMeshesTest, AnEntityGetsTheMeshesOfItsNode) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "One", "mesh": 0}, {"name": "Two", "mesh": 1})", .RootNodes = "0, 1", .Meshes = {{0}, {0, 1}}, .Materials = TwoColors}));
    const auto entity{MakeEntityOf(Registry.get<ModelNode>(Find("Two")))};
    Loader->AddMissingMeshes();
    ASSERT_TRUE(Registry.all_of<MeshNode>(entity));
    const auto& meshes{Registry.get<MeshNode>(entity).Meshes};
    ASSERT_EQ(meshes.size(), 2u);
    EXPECT_EQ(MaterialOf(meshes[0]), MaterialOf(MeshesOf("Two")[0]));
    EXPECT_EQ(MaterialOf(meshes[1]), MaterialOf(MeshesOf("Two")[1]));
    EXPECT_EQ(Registry.get<RelativeTransform>(entity).Value.Position, glm::vec3(1.f, 2.f, 3.f)) << "where the scene puts it";
}

TEST_F(MissingMeshesTest, TheMeshesOfASkewedNodeAreSkewed) {
    // Under a group without meshes, and under a node that is skewed too.
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Group", "scale": [1, 2, 3], "children": [1]},
                                    {"name": "Parent", "mesh": 0, "rotation": [0, 0, 0.38268343, 0.92387953], "children": [2]},
                                    {"name": "Child", "mesh": 0, "rotation": [0.38268343, 0, 0, 0.92387953]})"}));
    ASSERT_NE(MeshOf("Parent"), MeshOf("Child")) << "each has a skew of its own";
    for (const auto* const name : {"Parent", "Child"}) {
        const auto entity{MakeEntityOf(Registry.get<ModelNode>(Find(name)))};
        Loader->AddMissingMeshes();
        const auto& meshes{Registry.get<MeshNode>(entity).Meshes};
        const auto expected{Assets->Meshes.Read(MeshOf(name)).Vertices};
        EXPECT_EQ(Assets->Meshes.Read(Registry.get<Mesh>(meshes.front()).Value).Vertices, expected);
    }
}

TEST_F(MissingMeshesTest, NodesWithTheSameNameAreToldApart) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Quad", "mesh": 0}, {"name": "Quad", "mesh": 1})", .RootNodes = "0, 1", .Meshes = {{0}, {1}}, .Materials = TwoColors}));
    std::vector<ModelNode> nodes{};
    for (const auto [entity, node, meshNode] : Registry.view<const ModelNode, const MeshNode>().each()) {
        nodes.push_back(node);
    }
    ASSERT_EQ(nodes.size(), 2u);
    EXPECT_NE(nodes[0].Occurrence, nodes[1].Occurrence);
    for (const auto& node : nodes) {
        const auto entity{MakeEntityOf(node)};
        Loader->AddMissingMeshes();
        const auto color{MaterialOf(Registry.get<MeshNode>(entity).Meshes.front()).ColorDiffuse};
        EXPECT_EQ(color.g > 0.5f, node.Occurrence == 1) << "the second is green";
    }
}

TEST_F(MissingMeshesTest, WhatIsDrawnStaysAsItIs) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Quad", "mesh": 0})"}));
    const auto meshes{MeshesOf("Quad")};
    const auto count{Assets->Meshes.GetCount()};
    Loader->AddMissingMeshes();
    EXPECT_EQ(MeshesOf("Quad"), meshes);
    EXPECT_EQ(Assets->Meshes.GetCount(), count);
}

TEST_F(MissingMeshesTest, AModelThatIsGoneLeavesTheEntityWithItsModelNode) {
    const auto entity{MakeEntityOf({.Model = "Lost/Castle.obj", .Node = "Tower"})};
    Loader->AddMissingMeshes();
    EXPECT_FALSE(Registry.all_of<MeshNode>(entity));
    EXPECT_EQ(Registry.get<ModelNode>(entity).Node, "Tower") << "saving the scene again does not lose it";
    EXPECT_THAT(LogTesting::Messages(LogLevel::Error), testing::SizeIs(1));
}

TEST_F(MissingMeshesTest, ANodeThatIsGoneLeavesTheOthers) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Quad", "mesh": 0})"}));
    const auto model{Registry.get<ModelNode>(Find("Quad")).Model};
    const auto gone{MakeEntityOf({.Model = model, .Node = "Tower"})};
    const auto there{MakeEntityOf({.Model = model, .Node = "Quad"})};
    Loader->AddMissingMeshes();
    EXPECT_FALSE(Registry.all_of<MeshNode>(gone));
    EXPECT_TRUE(Registry.all_of<MeshNode>(there));
    EXPECT_THAT(LogTesting::Messages(LogLevel::Warning), testing::SizeIs(1));
}

TEST_F(MissingMeshesTest, TheLayersThatHideTheNodeComeWithTheMeshes) {
    ASSERT_TRUE(Import({.Nodes = R"({"name": "Roof", "mesh": 0, "extras": {"HiddenInLayers": "ShadowCasters"}})"}));
    const auto entity{MakeEntityOf(Registry.get<ModelNode>(Find("Roof")))};
    Loader->AddMissingMeshes();
    ASSERT_TRUE(Registry.all_of<HiddenInLayers>(entity));
    EXPECT_TRUE(Registry.get<HiddenInLayers>(entity).Layers.Contains(RenderLayer::ShadowCasters));
}
