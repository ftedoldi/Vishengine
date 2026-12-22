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
    const uint32_t id{drawables.AddInstance(First)};
    EXPECT_EQ(drawables.AddInstance(First), id);
    EXPECT_NE(drawables.AddInstance(SameMeshOtherMaterial), id);

    ASSERT_EQ(drawables.GetAll().size(), 2u);
    EXPECT_EQ(drawables.GetAll()[id].Key, First);
    EXPECT_EQ(drawables.GetAll()[id].InstanceCount, 2u);
}

TEST(SceneDrawables, AnIDStaysWhileItHasInstances) {
    SceneDrawables drawables{};
    const uint32_t id{drawables.AddInstance(First)};
    EXPECT_EQ(drawables.AddInstance(First), id);
    drawables.RemoveInstance(id);
    EXPECT_EQ(drawables.AddInstance(First), id);
    EXPECT_EQ(drawables.GetAll()[id].InstanceCount, 2u);
}

TEST(SceneDrawables, TheIDOfADrawableWithoutInstancesIsUsedAgain) {
    SceneDrawables drawables{};
    const uint32_t id{drawables.AddInstance(First)};
    drawables.RemoveInstance(id);
    EXPECT_EQ(drawables.GetAll()[id].InstanceCount, 0u);

    EXPECT_EQ(drawables.AddInstance(SameMeshOtherMaterial), id);
    EXPECT_EQ(drawables.GetAll().size(), 1u);
    EXPECT_EQ(drawables.GetAll()[id].Key, SameMeshOtherMaterial);
}
