// The objects made from code: the same components as the loaded models, which use the same factory.

#include "AssetStores/Handle.h"
#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MaterialStore.h"
#include "AssetStores/MeshAsset.h"
#include "AssetStores/MeshStore.h"
#include "Coordinates/Transform.h"
#include "Support/GlmTesting.h"
#include "Support/GpuTest.h"
#include "Support/SceneTesting.h"

#include "AssetStores/AssetLibrary.h"
#include "AssetStores/MeshShapes.h"
#include "Components/BoundingBox.h"
#include "Components/Material.h"
#include "Components/Mesh.h"
#include "Components/MeshNode.h"
#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Core/EntityUtils.h"
#include "Core/Factories/MeshNodeFactory.h"
#include "Coordinates/CoordinateUtils.h"
#include "Core/TransformUtils.h"
#include "Systems/TransformSystem.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <memory>
#include <vector>

using MeshNodeFactory::MeshPart;
using testing::ElementsAre;

namespace {

class MeshNodeFactoryTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Assets = std::make_unique<AssetLibrary>(Registry, Device());
        Red = Assets->Materials.Add({.ColorDiffuse = {1.f, 0.f, 0.f, 1.f}});
        Green = Assets->Materials.Add({.ColorDiffuse = {0.f, 1.f, 0.f, 1.f}});
        Cube = Assets->Meshes.Add(MeshShapes::MakeBox(glm::vec3{1.f}));
        Floor = Assets->Meshes.Add(MeshShapes::MakePlane({4.f, 5.f}));
    }

    entt::entity MakeNode(const std::vector<MeshPart>& parts) {
        const auto entity{Registry.create()};
        MeshNodeFactory::AddMeshes(Registry, entity, Assets->Meshes, parts);
        return entity;
    }

    const std::vector<entt::entity>& MeshesOf(const entt::entity node) { return Registry.get<MeshNode>(node).Meshes; }

    entt::registry Registry{};
    std::unique_ptr<AssetLibrary> Assets{};
    Handle<MaterialAsset> Red{};
    Handle<MaterialAsset> Green{};
    Handle<MeshAsset> Cube{};
    Handle<MeshAsset> Floor{};
};

}

TEST_F(MeshNodeFactoryTest, EachPartIsAMeshEntityOwnedByTheNode) {
    const auto node{MakeNode({{Cube, Red}, {Floor, Green}})};
    EXPECT_TRUE((Registry.all_of<MeshNode, Relationship, RelativeTransform, WorldTransform, TransformDirtyFlag, BoundingBox>(node)));
    ASSERT_EQ(MeshesOf(node).size(), 2u);
    const auto cube{MeshesOf(node)[0]};
    const auto floor{MeshesOf(node)[1]};
    EXPECT_EQ(Registry.get<Mesh>(cube).Value, Cube);
    EXPECT_EQ(Registry.get<Material>(cube).Value, Red);
    EXPECT_EQ(Registry.get<Mesh>(floor).Value, Floor);
    EXPECT_EQ(Registry.get<Material>(floor).Value, Green);
    for (const auto mesh : MeshesOf(node)) {
        EXPECT_EQ(Registry.get<MeshOwner>(mesh).Node, node);
        EXPECT_TRUE(Registry.all_of<WorldTransform>(mesh));
        EXPECT_FALSE((Registry.any_of<Relationship, RelativeTransform>(mesh))) << "meshes are not part of the hierarchy";
    }
}

TEST_F(MeshNodeFactoryTest, TheBoxOfTheNodeContainsAllItsMeshes) {
    const auto node{MakeNode({{Cube, Red}, {Floor, Green}})};
    const auto& box{Registry.get<BoundingBox>(node).Box};
    EXPECT_VEC3_NEAR(box.Min, glm::vec3(-4.f, -1.f, -5.f), 1e-6f);
    EXPECT_VEC3_NEAR(box.Max, glm::vec3(4.f, 1.f, 5.f), 1e-6f);
}

TEST_F(MeshNodeFactoryTest, ANewEntityIsPlacedAtTheOrigin) {
    const auto node{MakeNode({{Cube, Red}})};
    EXPECT_EQ(Registry.get<Relationship>(node).Parent, entt::entity{entt::null});
    EXPECT_VEC3_NEAR(Registry.get<RelativeTransform>(node).Value.Position, glm::vec3{0.f}, 0.f);
}

TEST_F(MeshNodeFactoryTest, TheMeshesFollowTheTransformThatTheEntityAlreadyHas) {
    const auto parent{SceneTesting::MakeNode(Registry, Transform{{10.f, 0.f, 0.f}})};
    const auto node{Registry.create()};
    TransformUtils::AddTransform(Registry, node, Transform{{0.f, 2.f, 0.f}}, parent);
    // Already placed: the meshes must not wait for the node to move again.
    TransformSystem{}.Update(Registry);
    MeshNodeFactory::AddMeshes(Registry, node, Assets->Meshes, std::vector<MeshPart>{{Cube, Red}});

    EXPECT_EQ(Registry.get<Relationship>(node).Parent, parent);
    EXPECT_THAT(Registry.get<Relationship>(parent).Children, ElementsAre(node));
    TransformSystem{}.Update(Registry);
    EXPECT_VEC3_NEAR(Registry.get<WorldTransform>(MeshesOf(node).front()).Value.Position, glm::vec3(10.f, 2.f, 0.f), 1e-6f);
    const auto worldBox{CoordUtils::ComputeWorldSpaceBox(node, Registry)};
    EXPECT_VEC3_NEAR(worldBox.Min, glm::vec3(9.f, 1.f, -1.f), 1e-6f);
    EXPECT_VEC3_NEAR(worldBox.Max, glm::vec3(11.f, 3.f, 1.f), 1e-6f);
}

TEST_F(MeshNodeFactoryTest, ManyNodesShareTheSameMesh) {
    for (int i{0}; i < 100; ++i) {
        static_cast<void>(MakeNode({{Cube, Red}}));
    }
    EXPECT_EQ(Assets->Meshes.GetCount(), 2u) << "the cube and the floor";
    EXPECT_EQ(Registry.view<Mesh>().size(), 100u);
}

TEST_F(MeshNodeFactoryTest, AHeldMeshCanBeGivenToNewObjectsAfterTheOthersAreGone) {
    const HeldMesh ball{Assets->Meshes, Assets->Meshes.Add(MeshShapes::MakeSphere(0.5f))};
    const HeldMaterial look{Assets->Materials, Assets->Materials.Add({.ColorDiffuse = {1.f, 1.f, 1.f, 1.f}})};
    const auto first{MakeNode({{ball.Get(), look.Get()}})};
    EntityUtils::DestroyHierarchy(Registry, first);
    ASSERT_NE(Assets->Meshes.Get(ball.Get()), nullptr);
    const auto second{MakeNode({{ball.Get(), look.Get()}})};
    EXPECT_EQ(Registry.get<Mesh>(MeshesOf(second).front()).Value, ball.Get());
}
