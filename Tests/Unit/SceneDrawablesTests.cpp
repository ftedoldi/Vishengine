#include "AssetStores/Handle.h"
#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MeshAsset.h"
#include "RenderingComponents/SceneDrawables.h"

#include <gtest/gtest.h>

namespace {

constexpr DrawableKey First{.Mesh = Handle<MeshAsset>{0, 0}, .Material = Handle<MaterialAsset>{0, 0}};
constexpr DrawableKey SameMeshOtherMaterial{.Mesh = Handle<MeshAsset>{0, 0}, .Material = Handle<MaterialAsset>{1, 0}};

}

TEST(SceneDrawables, TheInstancesOfAMeshWithAMaterialShareAnID) {
    SceneDrawables drawables{};
    const uint32_t id{drawables.AddInstances(First, 1)};
    EXPECT_EQ(drawables.AddInstances(First, 1), id);
    EXPECT_NE(drawables.AddInstances(SameMeshOtherMaterial, 1), id);

    ASSERT_EQ(drawables.GetAll().size(), 2u);
    EXPECT_EQ(drawables.GetAll()[id].Key, First);
    EXPECT_EQ(drawables.GetAll()[id].InstanceCount, 2u);
}

TEST(SceneDrawables, AnIDStaysWhileItHasInstances) {
    SceneDrawables drawables{};
    const uint32_t id{drawables.AddInstances(First, 1)};
    EXPECT_EQ(drawables.AddInstances(First, 1), id);
    drawables.RemoveInstances(id, 1);
    EXPECT_EQ(drawables.AddInstances(First, 1), id);
    EXPECT_EQ(drawables.GetAll()[id].InstanceCount, 2u);
}

TEST(SceneDrawables, TheIDOfADrawableWithoutInstancesIsUsedAgain) {
    SceneDrawables drawables{};
    const uint32_t id{drawables.AddInstances(First, 1)};
    drawables.RemoveInstances(id, 1);
    EXPECT_EQ(drawables.GetAll()[id].InstanceCount, 0u);

    EXPECT_EQ(drawables.AddInstances(SameMeshOtherMaterial, 1), id);
    EXPECT_EQ(drawables.GetAll().size(), 1u);
    EXPECT_EQ(drawables.GetAll()[id].Key, SameMeshOtherMaterial);
}

TEST(SceneDrawables, ManyInstancesAreCountedAtOnce) {
    SceneDrawables drawables{};
    const uint32_t id{drawables.AddInstances(First, 1000)};
    EXPECT_EQ(drawables.AddInstances(First, 1), id);
    EXPECT_EQ(drawables.GetAll()[id].InstanceCount, 1001u);
    drawables.RemoveInstances(id, 1000);
    EXPECT_EQ(drawables.AddInstances(First, 5), id) << "one was left";
    EXPECT_EQ(drawables.GetAll()[id].InstanceCount, 6u);
    drawables.RemoveInstances(id, 6);
    EXPECT_EQ(drawables.AddInstances(SameMeshOtherMaterial, 2), id) << "its ID is free";
}
