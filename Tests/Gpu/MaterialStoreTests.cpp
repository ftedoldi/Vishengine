#include "AssetStores/Handle.h"
#include "AssetStores/MaterialAsset.h"
#include "AssetStores/TextureStore.h"
#include "Components/Material.h"
#include "Support/GlmTesting.h"
#include "Support/GpuTest.h"

#include "AssetStores/MaterialStore.h"

#include <entt/entt.hpp>
#include <gtest/gtest.h>

#include <memory>

namespace {

constexpr MaterialAsset Red{.ColorDiffuse = {1.f, 0.f, 0.f, 1.f}};
constexpr MaterialAsset Green{.ColorDiffuse = {0.f, 1.f, 0.f, 1.f}};

// The store of the textures needs the device, though no texture is loaded here.
class MaterialStoreTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Textures = std::make_unique<TextureStore>(Device());
        Materials = std::make_unique<MaterialStore>(Registry, *Textures);
    }

    entt::entity MakeEntity(const Handle<MaterialAsset> material) {
        const auto entity{Registry.create()};
        Registry.emplace<Material>(entity, material);
        return entity;
    }

    entt::registry Registry{};
    std::unique_ptr<TextureStore> Textures{};
    std::unique_ptr<MaterialStore> Materials{};
};

}

TEST_F(MaterialStoreTest, KeepsTheMaterials) {
    const auto red{Materials->Add(Red)};
    const auto green{Materials->Add(Green)};
    EXPECT_EQ(*Materials->Get(red), Red);
    EXPECT_EQ(*Materials->Get(green), Green);
}

TEST_F(MaterialStoreTest, IdenticalMaterialsCanBeShared) {
    const auto red{Materials->FindOrAdd(Red)};
    EXPECT_EQ(Materials->FindOrAdd(Red), red);
    EXPECT_NE(Materials->FindOrAdd(Green), red);
    EXPECT_NE(Materials->Add(Red), red) << "explicitly another one";
}

TEST_F(MaterialStoreTest, AMaterialIsReleasedWithTheLastEntityThatUsesIt) {
    const auto red{Materials->Add(Red)};
    const auto first{MakeEntity(red)};
    const auto second{MakeEntity(red)};
    Registry.destroy(first);
    EXPECT_NE(Materials->Get(red), nullptr);
    Registry.remove<Material>(second);
    EXPECT_EQ(Materials->Get(red), nullptr);
    EXPECT_EQ(Materials->GetCount(), 0u);
}

TEST_F(MaterialStoreTest, AnUnusedMaterialStays) {
    const auto red{Materials->Add(Red)};
    Registry.destroy(MakeEntity(Materials->Add(Green)));
    EXPECT_NE(Materials->Get(red), nullptr);
}

TEST_F(MaterialStoreTest, ReplacedMaterialsAreReleased) {
    const auto red{Materials->Add(Red)};
    const auto green{Materials->Add(Green)};
    const auto entity{MakeEntity(red)};
    Registry.replace<Material>(entity, green);
    EXPECT_EQ(Materials->Get(red), nullptr);
    EXPECT_NE(Materials->Get(green), nullptr);
    Registry.replace<Material>(entity, green);
    EXPECT_NE(Materials->Get(green), nullptr) << "replaced by itself";
    Registry.patch<Material>(entity, [](Material& material) { material.Value = {}; });
    EXPECT_EQ(Materials->Get(green), nullptr);
    EXPECT_NO_FATAL_FAILURE(Registry.destroy(entity));
}

TEST_F(MaterialStoreTest, EntitiesThatReuseAnIdentifierAreCounted) {
    const auto red{Materials->Add(Red)};
    MakeEntity(red);
    for (int i{0}; i < 5; ++i) {
        Registry.destroy(MakeEntity(red));
    }
    EXPECT_NE(Materials->Get(red), nullptr);
}

TEST_F(MaterialStoreTest, CountsTheEntitiesThatAlreadyExist) {
    Materials.reset();
    const auto entity{Registry.create()};
    Registry.emplace<Material>(entity);
    Materials = std::make_unique<MaterialStore>(Registry, *Textures);
    EXPECT_NO_FATAL_FAILURE(Registry.destroy(entity));
}

TEST_F(MaterialStoreTest, UpdateChangesTheMaterial) {
    const auto handle{Materials->Add(Red)};
    Materials->Update(handle, Green);
    EXPECT_EQ(*Materials->Get(handle), Green);
    EXPECT_NO_FATAL_FAILURE(Materials->Update(Handle<MaterialAsset>{}, Red));
}

TEST_F(MaterialStoreTest, StopsListeningToTheRegistryWhenDestroyed) {
    const auto entity{MakeEntity(Materials->Add(Red))};
    Materials.reset();
    EXPECT_NO_FATAL_FAILURE(Registry.destroy(entity));
}

TEST_F(MaterialStoreTest, AHeldMaterialOutlivesTheEntitiesThatUseIt) {
    const HeldMaterial held{*Materials, Materials->Add(Red)};
    Registry.destroy(MakeEntity(held.Get()));
    ASSERT_NE(Materials->Get(held.Get()), nullptr);
    // Still usable for the next ones.
    Registry.destroy(MakeEntity(held.Get()));
    EXPECT_NE(Materials->Get(held.Get()), nullptr);
}

TEST_F(MaterialStoreTest, AHeldMaterialIsReleasedWithItsHolder) {
    Handle<MaterialAsset> red{};
    {
        const HeldMaterial held{*Materials, Materials->Add(Red)};
        red = held.Get();
    }
    EXPECT_EQ(Materials->Get(red), nullptr) << "not kept as one that has never been used";
}

TEST_F(MaterialStoreTest, AHeldMaterialStaysWhileEntitiesUseIt) {
    Handle<MaterialAsset> red{};
    entt::entity entity{};
    {
        const HeldMaterial held{*Materials, Materials->Add(Red)};
        red = held.Get();
        entity = MakeEntity(red);
    }
    EXPECT_NE(Materials->Get(red), nullptr);
    Registry.destroy(entity);
    EXPECT_EQ(Materials->Get(red), nullptr);
}

TEST_F(MaterialStoreTest, AHolderCanBeMoved) {
    HeldMaterial first{*Materials, Materials->Add(Red)};
    const auto red{first.Get()};
    HeldMaterial second{std::move(first)};
    // What is left in the moved one is what is tested.
    EXPECT_FALSE(first.Get());  // NOLINT(bugprone-use-after-move)
    EXPECT_EQ(second.Get(), red);
    HeldMaterial third{};
    third = std::move(second);
    EXPECT_NE(Materials->Get(red), nullptr) << "a single reference, moved";
    third = HeldMaterial{};
    EXPECT_EQ(Materials->Get(red), nullptr);
}
