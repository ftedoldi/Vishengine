// The GPU copy of the scene and the culling done by the compute shader.

#include "AssetStores/Handle.h"
#include "AssetStores/MeshAsset.h"
#include "AssetStores/MeshStore.h"
#include "Components/Material.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/ProjectionUtils.h"
#include "Coordinates/Transform.h"
#include "Core/Log.h"
#include "DataStructures/Box.h"
#include "DataStructures/Plane.h"
#include "Support/GlmTesting.h"
#include "Support/GpuTest.h"
#include "Support/LogTesting.h"
#include "Support/SceneTesting.h"
#include "Support/TestDrawable.h"

#include "AssetStores/AssetLibrary.h"
#include "Components/Mesh.h"
#include "Components/MeshNode.h"
#include "Components/RenderingComponents.h"
#include "Core/Factories/MeshNodeFactory.h"
#include "DataStructures/Frustum.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Platform/Paths.h"
#include "Rendering/GpuScene.h"
#include "Resources/InstancedMeshes.h"
#include "Systems/TransformSystem.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>

#include <algorithm>
#include <memory>
#include <random>
#include <set>
#include <tuple>
#include <vector>

using testing::IsEmpty;
using testing::UnorderedElementsAre;
using testing::UnorderedElementsAreArray;

namespace {

class GpuSceneTest : public GpuTest {
protected:
    void SetUp() override {
        GpuTest::SetUp();
        if (IsSkipped()) {
            return;
        }
        Log::Clear();
        Assets = std::make_unique<AssetLibrary>(Registry, Device());
        InstancingPipeline = std::make_unique<GpuPipeline>(GpuPipeline::Compute(Device(), Paths::GetSpirvDirectory() / "WriteInstances.spv"));
        CullingPipeline = std::make_unique<GpuPipeline>(GpuPipeline::Compute(Device(), Paths::GetSpirvDirectory() / "CullInstances.spv"));
        ASSERT_THAT(LogTesting::Messages(LogLevel::Error), IsEmpty());
        Scene = std::make_unique<GpuScene>(Registry, Device(), Assets->Meshes, Assets->Materials);
    }

    Mesh MakeShape(const glm::vec3 min = glm::vec3{-1.f}, const glm::vec3 max = glm::vec3{1.f}) {
        const auto corners{Box{min, max}.GetVertices()};
        return {Assets->Meshes.Add(RawMeshData{.Vertices = {corners.begin(), corners.end()},
                                                     .Indices = {0, 1, 2, 5, 6, 7},
                                                     .TextureCoords = std::vector<glm::vec2>(8),
                                                     .Normals = std::vector<glm::vec3>(8, glm::vec3{0.f, 1.f, 0.f})})};
    }

    // A box from min to max (only its corners matter here).
    TestDrawable MakeMesh(const glm::vec3 min = glm::vec3{-1.f}, const glm::vec3 max = glm::vec3{1.f}, const glm::vec4 color = glm::vec4{1.f}) {
        return {MakeShape(min, max), {Assets->Materials.FindOrAdd({.ColorDiffuse = color})}};
    }

    entt::entity AddInstance(const TestDrawable& drawable, const Transform& transform = Transform{}) { return drawable.AddInstance(Registry, transform); }

    void Move(const entt::entity entity, const Transform& transform) {
        Registry.patch<WorldTransform>(entity, [&transform](WorldTransform& worldTransform) { worldTransform.Value = transform; });
    }

    // The frustum of a box.
    static Frustum MakeFrustum(const Box& box) {
        Frustum frustum{};
        frustum.Planes = {Plane{{1.f, 0.f, 0.f}, -box.Min.x}, Plane{{-1.f, 0.f, 0.f}, box.Max.x},
                          Plane{{0.f, 1.f, 0.f}, -box.Min.y}, Plane{{0.f, -1.f, 0.f}, box.Max.y},
                          Plane{{0.f, 0.f, 1.f}, -box.Min.z}, Plane{{0.f, 0.f, -1.f}, box.Max.z}};
        return frustum;
    }

    std::vector<entt::entity> Visible(const Frustum& frustum, const std::size_t view = 0, const RenderLayer layer = RenderLayer::SceneMeshes) {
        Scene->Update(*InstancingPipeline);
        Scene->Cull(view, frustum, layer, *CullingPipeline);
        return Scene->ReadVisibleEntities(view);
    }

    std::vector<entt::entity> VisibleInBox(const float halfWidth) { return Visible(MakeFrustum(Box{glm::vec3{-halfWidth}, glm::vec3{halfWidth}})); }

    // The default frustum contains everything.
    std::vector<entt::entity> Everything() { return Visible(Frustum{}); }

    entt::registry Registry{};
    std::unique_ptr<AssetLibrary> Assets{};
    std::unique_ptr<GpuPipeline> CullingPipeline{};
    std::unique_ptr<GpuPipeline> InstancingPipeline{};
    std::unique_ptr<GpuScene> Scene{};
};

}

// ---------------------------------------------------------------------------------------------------------------------
// Instances
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(GpuSceneTest, AnEmptySceneCanBeCulled) {
    EXPECT_THAT(Everything(), IsEmpty());
    EXPECT_THAT(Scene->GetBatches(), IsEmpty());
}

TEST_F(GpuSceneTest, FollowsEntitiesAddedInAnyOrderOfComponents) {
    const auto mesh{MakeMesh()};
    const auto transformFirst{AddInstance(mesh)};
    const auto meshFirst{Registry.create()};
    Registry.emplace<Mesh>(meshFirst, mesh.Mesh);
    Registry.emplace<WorldTransform>(meshFirst);
    Registry.emplace<Material>(meshFirst, mesh.Material);
    const auto onlyMesh{Registry.create()};
    Registry.emplace<Mesh>(onlyMesh, mesh.Mesh);
    Registry.emplace<Material>(onlyMesh, mesh.Material);
    const auto withoutMaterial{Registry.create()};
    Registry.emplace<Mesh>(withoutMaterial, mesh.Mesh);
    Registry.emplace<WorldTransform>(withoutMaterial);
    const auto onlyTransform{Registry.create()};
    Registry.emplace<WorldTransform>(onlyTransform);
    EXPECT_THAT(Everything(), UnorderedElementsAre(transformFirst, meshFirst));
}

TEST_F(GpuSceneTest, IncludesTheEntitiesThatAlreadyExist) {
    const auto entity{AddInstance(MakeMesh())};
    Scene = std::make_unique<GpuScene>(Registry, Device(), Assets->Meshes, Assets->Materials);
    EXPECT_THAT(Everything(), UnorderedElementsAre(entity));
}

TEST_F(GpuSceneTest, FollowsDestroyedEntitiesAndRemovedComponents) {
    const auto mesh{MakeMesh()};
    const auto a{AddInstance(mesh)};
    const auto b{AddInstance(mesh)};
    const auto c{AddInstance(mesh)};
    const auto d{AddInstance(mesh)};
    ASSERT_THAT(Everything(), UnorderedElementsAre(a, b, c, d));
    Registry.destroy(b);
    EXPECT_THAT(Everything(), UnorderedElementsAre(a, c, d));
    Registry.remove<Mesh>(a);
    EXPECT_THAT(Everything(), UnorderedElementsAre(c, d));
    Registry.remove<WorldTransform>(d);
    EXPECT_THAT(Everything(), UnorderedElementsAre(c));
    Registry.destroy(c);
    EXPECT_THAT(Everything(), IsEmpty());
    EXPECT_EQ(Scene->GetInstanceCount(), 0u);
}

TEST_F(GpuSceneTest, EntitiesAddedAndDestroyedBeforeAnUpdateLeaveNoTrace) {
    const auto mesh{MakeMesh()};
    const auto kept{AddInstance(mesh)};
    const auto removed{AddInstance(mesh)};
    Registry.destroy(removed);
    const auto added{AddInstance(mesh)};
    EXPECT_THAT(Everything(), UnorderedElementsAre(kept, added));
}

TEST_F(GpuSceneTest, FollowsMovedEntities) {
    const auto entity{AddInstance(MakeMesh())};
    ASSERT_THAT(VisibleInBox(10.f), UnorderedElementsAre(entity));
    Move(entity, Transform{{50.f, 0.f, 0.f}});
    EXPECT_THAT(VisibleInBox(10.f), IsEmpty());
    Move(entity, Transform{{10.5f, 0.f, 0.f}});
    EXPECT_THAT(VisibleInBox(10.f), UnorderedElementsAre(entity));
}

TEST_F(GpuSceneTest, FollowsTheTransformSystem) {
    const auto node{SceneTesting::MakeNode(Registry)};
    const auto child{SceneTesting::MakeNode(Registry, Transform{{1.f, 0.f, 0.f}}, node)};
    const auto mesh{SceneTesting::AddMeshEntity(Registry, child)};
    Registry.emplace<Mesh>(mesh, MakeMesh().Mesh);
    Registry.emplace<Material>(mesh, MakeMesh().Material);
    TransformSystem{}.Init(Registry);
    ASSERT_THAT(VisibleInBox(10.f), UnorderedElementsAre(mesh));

    Registry.get<RelativeTransform>(node).Value.Position = {100.f, 0.f, 0.f};
    Registry.emplace_or_replace<TransformDirtyFlag>(node);
    TransformSystem{}.Update(Registry);
    EXPECT_THAT(VisibleInBox(10.f), IsEmpty());
}

TEST_F(GpuSceneTest, FollowsChangesOfMesh) {
    const auto small{MakeMesh(glm::vec3{-1.f}, glm::vec3{1.f})};
    const auto large{MakeMesh(glm::vec3{-60.f}, glm::vec3{60.f})};
    const auto entity{AddInstance(small, Transform{{50.f, 0.f, 0.f}})};
    AddInstance(large, Transform{{500.f, 0.f, 0.f}});
    ASSERT_THAT(VisibleInBox(10.f), IsEmpty());
    Registry.replace<Mesh>(entity, large.Mesh);
    EXPECT_THAT(VisibleInBox(10.f), UnorderedElementsAre(entity));
}

TEST_F(GpuSceneTest, OnlyTheChangesAreSentToTheGpu) {
    const auto mesh{MakeMesh()};
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 1000; ++i) {
        entities.push_back(AddInstance(mesh));
    }
    Scene->Update(*InstancingPipeline);
    EXPECT_EQ(Scene->GetUploadedInstanceCount(), 1000u);
    Scene->Update(*InstancingPipeline);
    EXPECT_EQ(Scene->GetUploadedInstanceCount(), 0u) << "nothing changed";
    Move(entities[500], Transform{{1.f, 0.f, 0.f}});
    Move(entities[500], Transform{{2.f, 0.f, 0.f}});
    Scene->Update(*InstancingPipeline);
    EXPECT_EQ(Scene->GetUploadedInstanceCount(), 1u);
    Move(entities[0], Transform{});
    Move(entities[999], Transform{});
    Scene->Update(*InstancingPipeline);
    EXPECT_EQ(Scene->GetUploadedInstanceCount(), 2u) << "not the whole range in between";
}

TEST_F(GpuSceneTest, InstancesOfAMeshThatDoesNotExistAreNotDrawn) {
    const auto valid{AddInstance(MakeMesh())};
    // A component with the handle of a mesh that was never created.
    const auto broken{Registry.create()};
    Registry.emplace<WorldTransform>(broken);
    Registry.emplace<Mesh>(broken, Handle<MeshAsset>{50, 1});
    Registry.emplace<Material>(broken, MakeMesh().Material);
    EXPECT_THAT(Everything(), UnorderedElementsAre(valid));
    EXPECT_NO_FATAL_FAILURE(Registry.destroy(broken));
}

TEST_F(GpuSceneTest, StopsListeningToTheRegistryWhenDestroyed) {
    const auto entity{AddInstance(MakeMesh())};
    Scene.reset();
    EXPECT_NO_FATAL_FAILURE(Move(entity, Transform{}));
    EXPECT_NO_FATAL_FAILURE(Registry.destroy(entity));
}

TEST_F(GpuSceneTest, MatchesTheRegistryAfterRandomChanges) {
    std::mt19937 random{31};
    std::uniform_real_distribution<float> position{-20.f, 20.f};
    std::vector<TestDrawable> meshes{};
    for (int i{0}; i < 10; ++i) {
        meshes.push_back(MakeMesh());
        // Kept alive by an instance far away from everything.
        AddInstance(meshes.back(), Transform{{10000.f, 0.f, 0.f}});
    }
    std::vector<entt::entity> entities{};
    for (int step{0}; step < 60; ++step) {
        for (int i{0}; i < 30; ++i) {
            const Transform transform{{position(random), position(random), position(random)}};
            switch (random() % 4) {
                case 0:
                case 1:
                    entities.push_back(AddInstance(meshes[random() % meshes.size()], transform));
                    break;
                case 2:
                    if (!entities.empty()) {
                        Move(entities[random() % entities.size()], transform);
                    }
                    break;
                default:
                    if (!entities.empty()) {
                        const auto index{random() % entities.size()};
                        Registry.destroy(entities[index]);
                        entities[index] = entities.back();
                        entities.pop_back();
                    }
                    break;
            }
        }
        std::vector<entt::entity> expected{};
        std::ranges::copy_if(entities, std::back_inserter(expected), [this](const entt::entity entity) {
            const auto distance{glm::abs(Registry.get<WorldTransform>(entity).Value.Position)};
            return std::max({distance.x, distance.y, distance.z}) <= 11.f;
        });
        ASSERT_THAT(VisibleInBox(10.f), UnorderedElementsAreArray(expected)) << "step " << step;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Culling
// ---------------------------------------------------------------------------------------------------------------------

struct CulledTransform {
    const char* Name{};
    Transform Value{};
    bool IsVisible{};
};

class GpuCullingCases : public GpuSceneTest, public testing::WithParamInterface<CulledTransform> {};

TEST_P(GpuCullingCases, Culling) {
    // Not centered on its origin: it spans [4, 6] x [-1, 1] x [-1, 1].
    const auto entity{AddInstance(MakeMesh({4.f, -1.f, -1.f}, {6.f, 1.f, 1.f}), GetParam().Value)};
    const auto visible{VisibleInBox(10.f)};
    if (GetParam().IsVisible) {
        EXPECT_THAT(visible, UnorderedElementsAre(entity));
    } else {
        EXPECT_THAT(visible, IsEmpty());
    }
}

INSTANTIATE_TEST_SUITE_P(
        Transforms, GpuCullingCases,
        testing::Values(CulledTransform{"Identity", Transform{}, true},
                        CulledTransform{"TouchingFromOutside", Transform{{5.9f, 0.f, 0.f}}, true},
                        CulledTransform{"JustOutside", Transform{{6.1f, 0.f, 0.f}}, false},
                        CulledTransform{"OutsideOnTheOtherSide", Transform{{-16.1f, 0.f, 0.f}}, false},
                        CulledTransform{"RotatedOutside", Transform{{0.f, 0.f, 7.f}, glm::angleAxis(glm::radians(-90.f), glm::vec3{0.f, 1.f, 0.f})}, false},
                        CulledTransform{"RotatedInside", Transform{{0.f, 0.f, 7.f}, glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 1.f, 0.f})}, true},
                        CulledTransform{"ScaledOutside", Transform{glm::vec3{0.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, 3.f}, false},
                        CulledTransform{"ScaledInside", Transform{{7.f, 0.f, 0.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, 0.5f}, true},
                        CulledTransform{"NegativeScaleInside", Transform{{14.f, 0.f, 0.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, -1.f}, true},
                        CulledTransform{"NegativeScaleAcrossTheBorder", Transform{{15.5f, 0.f, 0.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, -1.f}, true},
                        CulledTransform{"NegativeScaleOutside", Transform{{-6.5f, 0.f, 0.f}, glm::quat{0.f, 0.f, 0.f, 1.f}, -1.f}, false}),
        [](const auto& info) { return std::string{info.param.Name}; });

TEST_F(GpuSceneTest, CullingMatchesTheCpu) {
    std::mt19937 random{8};
    std::uniform_real_distribution<float> unit{-1.f, 1.f};
    std::vector<TestDrawable> meshes{};
    std::vector<Box> bounds{};
    for (int i{0}; i < 20; ++i) {
        const glm::vec3 center{unit(random) * 3.f, unit(random) * 3.f, unit(random) * 3.f};
        const glm::vec3 extent{0.1f + std::abs(unit(random)) * 4.f, 0.1f + std::abs(unit(random)) * 4.f, 0.1f + std::abs(unit(random)) * 4.f};
        bounds.emplace_back(center - extent, center + extent);
        meshes.push_back(MakeMesh(bounds.back().Min, bounds.back().Max));
    }
    struct Instance {
        entt::entity Entity{};
        Box WorldBox{};
    };
    std::vector<Instance> instances{};
    for (int i{0}; i < 3000; ++i) {
        const auto meshIndex{random() % meshes.size()};
        const Transform transform{{unit(random) * 150.f, unit(random) * 150.f, unit(random) * 150.f},
                                  glm::normalize(glm::angleAxis(3.14f * unit(random), glm::normalize(glm::vec3{unit(random), unit(random), 1.1f}))),
                                  0.2f + 3.f * std::abs(unit(random))};
        std::vector<glm::vec3> corners{};
        for (const auto& corner : bounds[meshIndex].GetVertices()) {
            corners.push_back(transform.TransformPosition(corner));
        }
        instances.push_back({AddInstance(meshes[meshIndex], transform), Box{corners}});
    }

    for (int i{0}; i < 30; ++i) {
        const glm::vec3 eye{unit(random) * 50.f, unit(random) * 50.f, unit(random) * 50.f};
        const auto view{glm::lookAt(eye, eye + glm::normalize(glm::vec3{unit(random), unit(random) * 0.8f, unit(random) + 1.2f}), glm::vec3{0.f, 1.f, 0.f})};
        const auto projection{i % 2 == 0 ? ProjectionUtils::MakePerspective(glm::radians(60.f), 1.6f, 0.1f, 120.f) : ProjectionUtils::MakeOrthographic(-30.f, 30.f, -20.f, 20.f, 1.f, 100.f)};
        const auto frustum{FrustumUtils::FromMatrix(projection * view)};

        const auto visible{Visible(frustum)};
        const std::set<entt::entity> visibleSet{visible.begin(), visible.end()};
        EXPECT_EQ(visibleSet.size(), visible.size()) << "an instance must not be drawn twice";
        for (const auto& [entity, box] : instances) {
            // Allow for the rounding of the two implementations.
            constexpr glm::vec3 tolerance{1e-2f};
            const bool isVisible{visibleSet.contains(entity)};
            if (FrustumUtils::IntersectsFrustum(Box{box.Min + tolerance, box.Max - tolerance}, frustum)) {
                EXPECT_TRUE(isVisible) << "visible instances must never be culled";
            } else if (!FrustumUtils::IntersectsFrustum(Box{box.Min - tolerance, box.Max + tolerance}, frustum)) {
                EXPECT_FALSE(isVisible);
            }
        }
        EXPECT_LT(visible.size(), 1500u) << "most of the scene is outside the view";
    }
}

TEST_F(GpuSceneTest, CullingFollowsAMeshThatChangesShape) {
    const auto still{AddInstance(MakeMesh())};
    const auto shape{MakeShape()};
    const auto moving{AddInstance({shape, {Assets->Materials.FindOrAdd({})}})};
    ASSERT_THAT(VisibleInBox(2.f), UnorderedElementsAre(still, moving));

    // Its vertices go far away, with its entity where it was.
    auto vertices{Assets->Meshes.Read(shape.Value).Vertices};
    for (auto& vertex : vertices) {
        vertex.x += 10.f;
    }
    const std::vector normals(vertices.size(), glm::vec3{0.f, 1.f, 0.f});
    Assets->Meshes.Update(shape.Value, vertices, normals);
    EXPECT_THAT(VisibleInBox(2.f), UnorderedElementsAre(still));
    EXPECT_THAT(Visible(MakeFrustum(Box{{8.f, -2.f, -2.f}, {12.f, 2.f, 2.f}})), UnorderedElementsAre(moving));

    // And back, in a frame where also the commands are made again.
    for (auto& vertex : vertices) {
        vertex.x -= 10.f;
    }
    Assets->Meshes.Update(shape.Value, vertices, normals);
    const auto added{AddInstance(MakeMesh(glm::vec3{-1.f}, glm::vec3{1.f}, {1.f, 0.f, 0.f, 1.f}))};
    EXPECT_THAT(VisibleInBox(2.f), UnorderedElementsAre(still, moving, added));
}

TEST_F(GpuSceneTest, EveryViewHasItsOwnResult) {
    const auto mesh{MakeMesh()};
    const auto left{AddInstance(mesh, Transform{{-50.f, 0.f, 0.f}})};
    const auto right{AddInstance(mesh, Transform{{50.f, 0.f, 0.f}})};
    Scene->Update(*InstancingPipeline);
    Scene->Cull(0, MakeFrustum(Box{{-60.f, -5.f, -5.f}, {-40.f, 5.f, 5.f}}), RenderLayer::SceneMeshes, *CullingPipeline);
    Scene->Cull(1, MakeFrustum(Box{{40.f, -5.f, -5.f}, {60.f, 5.f, 5.f}}), RenderLayer::SceneMeshes, *CullingPipeline);
    EXPECT_THAT(Scene->ReadVisibleEntities(0), UnorderedElementsAre(left));
    EXPECT_THAT(Scene->ReadVisibleEntities(1), UnorderedElementsAre(right));
    EXPECT_THAT(Scene->ReadVisibleEntities(7), IsEmpty()) << "never culled";
}

TEST_F(GpuSceneTest, WhatIsShownSomewhereIsTheSameViewInEveryFrame) {
    constexpr Handle<Framebuffer> first{3, 1};
    constexpr Handle<Framebuffer> second{0, 1};
    Scene->Update(*InstancingPipeline);
    const auto firstView{Scene->PrepareView(first)};
    const auto temporary{Scene->AcquireView()};
    const auto secondView{Scene->PrepareView(second)};
    const auto otherTemporary{Scene->AcquireView()};
    EXPECT_EQ(std::set({firstView, temporary, secondView, otherTemporary}).size(), 4u);
    for (int frame{0}; frame < 3; ++frame) {
        Scene->Update(*InstancingPipeline);
        // In any order. The temporary ones are used again, and are never one of the others.
        EXPECT_EQ(Scene->PrepareView(second), secondView);
        EXPECT_EQ(Scene->AcquireView(), temporary);
        EXPECT_EQ(Scene->PrepareView(first), firstView);
        EXPECT_EQ(Scene->AcquireView(), otherTemporary);
    }
}

TEST_F(GpuSceneTest, CullingTwiceDoesNotAccumulate) {
    const auto entity{AddInstance(MakeMesh())};
    for (int i{0}; i < 3; ++i) {
        EXPECT_THAT(Everything(), UnorderedElementsAre(entity));
    }
}

TEST_F(GpuSceneTest, ALayerDoesNotKeepTheMeshesHiddenInIt) {
    const auto mesh{MakeMesh()};
    const auto shown{AddInstance(mesh)};
    const auto hidden{AddInstance(mesh)};
    Registry.emplace<HiddenInLayers>(hidden, RenderLayers::Of({RenderLayer::Culling}));
    EXPECT_THAT(Visible(Frustum{}, 0, RenderLayer::Culling), UnorderedElementsAre(shown));
    EXPECT_THAT(Everything(), UnorderedElementsAre(shown, hidden)) << "the other layers draw it";

    Registry.patch<HiddenInLayers>(hidden, [](HiddenInLayers& layers) { layers.Layers = RenderLayers::Of({RenderLayer::ShadowCasters}); });
    EXPECT_THAT(Visible(Frustum{}, 0, RenderLayer::Culling), UnorderedElementsAre(shown, hidden));
    EXPECT_THAT(Visible(Frustum{}, 0, RenderLayer::ShadowCasters), UnorderedElementsAre(shown));

    Registry.remove<HiddenInLayers>(hidden);
    EXPECT_THAT(Visible(Frustum{}, 0, RenderLayer::ShadowCasters), UnorderedElementsAre(shown, hidden));
}

TEST_F(GpuSceneTest, TheMeshesOfANodeAreHiddenWithIt) {
    const auto mesh{MakeMesh()};
    const auto node{Registry.create()};
    MeshNodeFactory::AddMeshes(Registry, node, Assets->Meshes, std::vector<MeshNodeFactory::MeshPart>{{mesh.Mesh.Value, mesh.Material.Value}});
    const auto meshEntity{Registry.get<const MeshNode>(node).Meshes.front()};
    EXPECT_THAT(Visible(Frustum{}, 0, RenderLayer::Culling), UnorderedElementsAre(meshEntity));

    Registry.emplace<HiddenInLayers>(node, RenderLayers::Of({RenderLayer::Culling}));
    EXPECT_THAT(Visible(Frustum{}, 0, RenderLayer::Culling), IsEmpty());

    Registry.remove<HiddenInLayers>(node);
    EXPECT_THAT(Visible(Frustum{}, 0, RenderLayer::Culling), UnorderedElementsAre(meshEntity));
}

TEST_F(GpuSceneTest, TheCountsAreOfWhatTheLayerDraws) {
    const auto mesh{MakeMesh()};
    AddInstance(mesh);
    AddInstance(mesh, Transform{{50.f, 0.f, 0.f}});
    const auto hidden{AddInstance(mesh)};
    Registry.emplace<HiddenInLayers>(hidden, RenderLayers::Of({RenderLayer::Culling}));
    std::ignore = Visible(MakeFrustum(Box{glm::vec3{-5.f}, glm::vec3{5.f}}), 0, RenderLayer::Culling);

    const auto counts{Scene->ReadCullingCounts(0)};
    EXPECT_EQ(counts.Instances, 2u) << "the hidden one is not asked for";
    EXPECT_EQ(counts.KeptInstances, 1u);
    EXPECT_EQ(counts.Triangles, 4u) << "two triangles each";
    EXPECT_EQ(counts.KeptTriangles, 2u);
}

TEST_F(GpuSceneTest, ANonUniformScaleIsCulledAsLargeAsItIs) {
    const auto mesh{MakeMesh()};
    constexpr glm::quat straight{0.f, 0.f, 0.f, 1.f};
    // 20 units along X: it comes into the box from 8 units away. The other is as long along Y.
    const auto reaches{AddInstance(mesh, Transform{{8.f, 0.f, 0.f}, straight, {10.f, 1.f, 1.f}})};
    AddInstance(mesh, Transform{{8.f, 0.f, 0.f}, straight, {1.f, 10.f, 1.f}});
    // Turned by a quarter around Z: its Y is along X.
    const auto turned{AddInstance(mesh, Transform{{8.f, 0.f, 0.f}, glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 0.f, 1.f}), {1.f, 10.f, 1.f}})};
    EXPECT_THAT(VisibleInBox(5.f), UnorderedElementsAre(reaches, turned));
}

// Around the size of a compute work group.
class GpuCullingCounts : public GpuSceneTest, public testing::WithParamInterface<int> {};

TEST_P(GpuCullingCounts, EveryInstanceIsConsidered) {
    const auto mesh{MakeMesh()};
    std::vector<entt::entity> entities{};
    for (int i{0}; i < GetParam(); ++i) {
        entities.push_back(AddInstance(mesh));
    }
    EXPECT_THAT(Everything(), UnorderedElementsAreArray(entities));
}

INSTANTIATE_TEST_SUITE_P(Counts, GpuCullingCounts, testing::Values(1, 63, 64, 65, 128, 1000));

// ---------------------------------------------------------------------------------------------------------------------
// Batches
// ---------------------------------------------------------------------------------------------------------------------

TEST_F(GpuSceneTest, MeshesWithTheSameMaterialShareABatch) {
    constexpr glm::vec4 red{1.f, 0.f, 0.f, 1.f};
    constexpr glm::vec4 green{0.f, 1.f, 0.f, 1.f};
    for (const auto& color : {red, green, red, red}) {
        AddInstance(MakeMesh(glm::vec3{-1.f}, glm::vec3{1.f}, color));
    }
    Scene->Update(*InstancingPipeline);
    ASSERT_EQ(Scene->GetBatches().size(), 2u);
    EXPECT_EQ(Scene->GetBatches()[0].CommandCount, 3u);
    EXPECT_EQ(Scene->GetBatches()[1].CommandCount, 1u);
    EXPECT_EQ(Scene->GetCommandCount(), 4u);
    EXPECT_EQ(Assets->Materials.Get(Scene->GetBatches()[0].Material)->ColorDiffuse, red);
    EXPECT_EQ(Assets->Materials.Get(Scene->GetBatches()[1].Material)->ColorDiffuse, green);
}

TEST_F(GpuSceneTest, TheBatchesOfTwoSidedMaterialsAreLast) {
    const auto shape{MakeShape()};
    // Added first, so that the order of the materials alone would put them first.
    for (const auto red : {0.2f, 0.4f}) {
        AddInstance({shape, {Assets->Materials.Add({.ColorDiffuse = glm::vec4{red, 0.f, 0.f, 1.f}, .IsTwoSided = true})}});
    }
    for (const auto green : {0.2f, 0.4f, 0.6f}) {
        AddInstance({shape, {Assets->Materials.Add({.ColorDiffuse = glm::vec4{0.f, green, 0.f, 1.f}})}});
    }
    Scene->Update(*InstancingPipeline);
    ASSERT_EQ(Scene->GetBatches().size(), 5u);
    std::vector<bool> sides{};
    for (const auto& batch : Scene->GetBatches()) {
        sides.push_back(Assets->Materials.Get(batch.Material)->IsTwoSided);
    }
    EXPECT_EQ(sides, (std::vector{false, false, false, true, true}));
}

TEST_F(GpuSceneTest, TheBatchesOfBlendedMaterialsAreAfterTheMaskedOnes) {
    const auto shape{MakeShape()};
    AddInstance({shape, {Assets->Materials.Add({.ColorDiffuse = glm::vec4{0.1f}, .IsBlended = true})}});
    AddInstance({shape, {Assets->Materials.Add({.ColorDiffuse = glm::vec4{0.2f}, .IsMasked = true})}});
    Scene->Update(*InstancingPipeline);
    EXPECT_TRUE(Scene->Has(AlphaMode::Blend));
    EXPECT_FALSE(Scene->Has(AlphaMode::Opaque));
    const auto opaque{AddInstance({shape, {Assets->Materials.Add({.ColorDiffuse = glm::vec4{0.3f}})}})};
    Scene->Update(*InstancingPipeline);
    ASSERT_EQ(Scene->GetBatches().size(), 3u);
    EXPECT_EQ(Scene->GetBatches()[0].Material, Registry.get<Material>(opaque).Value);
    EXPECT_EQ(Assets->Materials.Get(Scene->GetBatches()[1].Material)->GetAlphaMode(), AlphaMode::Mask);
    EXPECT_EQ(Assets->Materials.Get(Scene->GetBatches()[2].Material)->GetAlphaMode(), AlphaMode::Blend);
    Registry.clear<Material>();
    AddInstance(MakeMesh());
    Scene->Update(*InstancingPipeline);
    EXPECT_FALSE(Scene->Has(AlphaMode::Blend));
}

TEST_F(GpuSceneTest, InstancesOfAMeshShareACommand) {
    const auto mesh{MakeMesh()};
    for (int i{0}; i < 100; ++i) {
        AddInstance(mesh);
    }
    Scene->Update(*InstancingPipeline);
    EXPECT_EQ(Scene->GetCommandCount(), 1u);
}

TEST_F(GpuSceneTest, FollowsChangesOfMaterial) {
    const auto drawable{MakeMesh()};
    const auto entity{AddInstance(drawable)};
    AddInstance(drawable);
    Scene->Update(*InstancingPipeline);
    ASSERT_EQ(Scene->GetBatches().size(), 1u);
    Registry.replace<Material>(entity, Assets->Materials.Add({.ColorDiffuse = glm::vec4{0.5f}}));
    EXPECT_EQ(Everything().size(), 2u);
    EXPECT_EQ(Scene->GetBatches().size(), 2u);
}

TEST_F(GpuSceneTest, AMeshHasACommandForEachOfItsMaterials) {
    const auto white{MakeMesh()};
    const TestDrawable red{white.Mesh, {Assets->Materials.Add({.ColorDiffuse = glm::vec4{1.f, 0.f, 0.f, 1.f}})}};
    std::vector<entt::entity> entities{};
    for (int i{0}; i < 10; ++i) {
        entities.push_back(AddInstance(i % 3 == 0 ? red : white));
    }
    EXPECT_THAT(Everything(), UnorderedElementsAreArray(entities));
    EXPECT_EQ(Scene->GetCommandCount(), 2u);
    EXPECT_EQ(Scene->GetBatches().size(), 2u);
}

TEST_F(GpuSceneTest, FollowsRemovedMaterials) {
    const auto drawable{MakeMesh()};
    const auto a{AddInstance(drawable)};
    const auto b{AddInstance(drawable)};
    Registry.remove<Material>(a);
    EXPECT_THAT(Everything(), UnorderedElementsAre(b));
}

TEST_F(GpuSceneTest, DrawablesThatComeAndGoLeaveNoTrace) {
    const auto kept{AddInstance(MakeMesh())};
    for (int i{0}; i < 50; ++i) {
        const auto entity{AddInstance(MakeMesh(glm::vec3{-1.f}, glm::vec3{1.f}, glm::vec4{static_cast<float>(i + 1)}))};
        ASSERT_THAT(Everything(), UnorderedElementsAre(kept, entity));
        Registry.destroy(entity);
    }
    EXPECT_THAT(Everything(), UnorderedElementsAre(kept));
    EXPECT_EQ(Scene->GetCommandCount(), 1u);
    EXPECT_EQ(Assets->Materials.GetCount(), 1u);
}

TEST_F(GpuSceneTest, MeshesWithoutInstancesHaveNoCommand) {
    const auto a{AddInstance(MakeMesh())};
    AddInstance(MakeMesh());
    MakeMesh();
    Scene->Update(*InstancingPipeline);
    EXPECT_EQ(Scene->GetCommandCount(), 2u);
    Registry.destroy(a);
    Scene->Update(*InstancingPipeline);
    EXPECT_EQ(Scene->GetCommandCount(), 1u);
}

// ---------------------------------------------------------------------------------------------------------------------
// Instances without an entity
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class InstancedMeshesTest : public GpuSceneTest {
protected:
    // Instances of a mesh of which the scene is told where they are.
    entt::entity AddInstances(const TestDrawable& drawable, const std::vector<glm::vec3>& positions, const float scale = 1.f) {
        const auto owner{Registry.create()};
        Instanced.Meshes.push_back({.Owner = owner, .Mesh = drawable.Mesh.Value, .Material = drawable.Material.Value, .Scale = scale,
                                    .First = static_cast<uint32_t>(Positions.size()), .Count = static_cast<uint32_t>(positions.size())});
        Positions.append_range(positions);
        Instanced.Positions = Positions;
        return owner;
    }

    // The same, but the positions are in buffers of the GPU.
    entt::entity AddGpuInstances(const TestDrawable& drawable, const uint32_t first, const uint32_t count, const float scale = 1.f) {
        const auto owner{Registry.create()};
        Instanced.MeshesOnGpu.push_back({.Owner = owner, .Mesh = drawable.Mesh.Value, .Material = drawable.Material.Value, .Scale = scale, .First = first, .Count = count});
        return owner;
    }

    void SetGpuPositions(const std::vector<glm::vec3>& positions, const std::vector<glm::vec3>& previousPositions) {
        const auto fill{[](GpuBuffer& buffer, const std::vector<glm::vec3>& values) {
            std::vector<glm::vec4> elements{};
            elements.reserve(values.size());
            for (const auto value : values) {
                elements.emplace_back(value, 7.f);
            }
            buffer.SetData(elements);
        }};
        fill(PositionBuffer, positions);
        fill(PreviousPositionBuffer, previousPositions);
        Instanced.PositionsOnGpu.Positions = &PositionBuffer;
        Instanced.PositionsOnGpu.PreviousPositions = &PreviousPositionBuffer;
    }

    InstancedMeshes& Instanced{Registry.ctx().emplace<InstancedMeshes>()};

    // What Instanced names.
    std::vector<glm::vec3> Positions{};
    GpuBuffer PositionBuffer{Device(), GpuBufferUsage::Storage};
    GpuBuffer PreviousPositionBuffer{Device(), GpuBufferUsage::Storage};
};

}

TEST_F(InstancedMeshesTest, TheInstancesInTheViewAreSeen) {
    const auto mesh{MakeMesh()};
    const auto entity{AddInstance(mesh)};
    const auto owner{AddInstances(mesh, {{0.f, 0.f, 0.f}, {3.f, 0.f, 0.f}, {20.f, 0.f, 0.f}, {0.f, 50.f, 0.f}})};
    const auto other{AddInstances(MakeMesh(), {{0.f, 0.f, -20.f}, {0.f, 0.f, 1.f}})};
    EXPECT_THAT(VisibleInBox(5.f), UnorderedElementsAre(entity, owner, owner, other));
    EXPECT_THAT(Everything(), UnorderedElementsAre(entity, owner, owner, owner, owner, other, other));
    EXPECT_EQ(Scene->GetInstanceCount(), 7u);
    EXPECT_EQ(Scene->GetCommandCount(), 2u) << "all the instances of a mesh share a command";
}

TEST_F(InstancedMeshesTest, TheScaleOfTheInstancesCounts) {
    const auto mesh{MakeMesh()};
    const auto small{AddInstances(mesh, {{6.f, 0.f, 0.f}}, 0.5f)};
    const auto large{AddInstances(mesh, {{6.f, 0.f, 0.f}}, 2.f)};
    EXPECT_THAT(VisibleInBox(5.f), UnorderedElementsAre(large));
    EXPECT_THAT(VisibleInBox(5.6f), UnorderedElementsAre(small, large));
}

TEST_F(InstancedMeshesTest, TheInstancesAreTheOnesOfTheFrame) {
    const auto mesh{MakeMesh()};
    const auto entity{AddInstance(mesh)};
    std::ignore = AddInstances(mesh, std::vector(3, glm::vec3{0.f}));
    EXPECT_EQ(Everything().size(), 4u);

    // As many, elsewhere.
    Positions.assign(3, glm::vec3{100.f, 0.f, 0.f});
    Instanced.Positions = Positions;
    EXPECT_THAT(VisibleInBox(5.f), UnorderedElementsAre(entity));

    // More than the buffer had room for, with another entity before them.
    Positions.clear();
    Instanced = {};
    const auto many{AddInstances(mesh, std::vector(5000, glm::vec3{1.f}))};
    const auto second{AddInstance(mesh)};
    const auto seen{VisibleInBox(5.f)};
    EXPECT_EQ(seen.size(), 5002u);
    EXPECT_EQ(std::ranges::count(seen, many), 5000);
    EXPECT_EQ(std::ranges::count(seen, second), 1);

    // None: their drawable goes, if nothing else uses it.
    Instanced = {};
    EXPECT_THAT(Everything(), UnorderedElementsAre(entity, second));
    Registry.ctx().erase<InstancedMeshes>();
    EXPECT_THAT(Everything(), UnorderedElementsAre(entity, second));
}

TEST_F(InstancedMeshesTest, AnInstanceCanBeTheOnlyThingInTheScene) {
    const auto mesh{MakeMesh()};
    const auto owner{AddInstances(mesh, {{0.f, 0.f, 0.f}})};
    EXPECT_THAT(Everything(), UnorderedElementsAre(owner));
    Instanced = {};
    EXPECT_THAT(Everything(), IsEmpty());
    EXPECT_EQ(Scene->GetCommandCount(), 0u);
}

TEST_F(InstancedMeshesTest, ThePositionsOnTheGpuAreBetweenTheLastTwo) {
    const auto mesh{MakeMesh()};
    // The first two are of nobody.
    SetGpuPositions({{0.f, 0.f, 0.f}, {0.f, 0.f, 0.f}, {40.f, 0.f, 0.f}, {0.f, 40.f, 0.f}}, {{0.f, 0.f, 0.f}, {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f}, {0.f, 40.f, 0.f}});
    const auto owner{AddGpuInstances(mesh, 2, 2)};
    Instanced.PositionsOnGpu.Alpha = 0.25f;
    Instanced.PositionsOnGpu.Origin = {100.f, 0.f, 0.f};
    const auto countAround{[&](const glm::vec3 center) { return Visible(MakeFrustum(Box{center - 0.1f, center + 0.1f})).size(); }};
    // One is a quarter of the way from the origin to 40, the other has not moved.
    EXPECT_EQ(countAround({110.f, 0.f, 0.f}), 1u);
    EXPECT_EQ(countAround({100.f, 40.f, 0.f}), 1u);
    EXPECT_EQ(countAround({140.f, 0.f, 0.f}), 0u);
    EXPECT_EQ(countAround({100.f, 0.f, 0.f}), 0u);
    EXPECT_THAT(Everything(), UnorderedElementsAre(owner, owner));
}

TEST_F(InstancedMeshesTest, InstancesOfAllKindsStandTogether) {
    const auto mesh{MakeMesh()};
    const auto entity{AddInstance(mesh)};
    // Around the size of a group of the shader, so that none of them writes on the ones of another.
    const auto onCpu{AddInstances(mesh, std::vector(65, glm::vec3{0.f}))};
    SetGpuPositions(std::vector(500, glm::vec3{0.f}), std::vector(500, glm::vec3{0.f}));
    const auto first{AddGpuInstances(mesh, 0, 63)};
    const auto second{AddGpuInstances(MakeMesh(), 63, 1)};
    const auto third{AddGpuInstances(mesh, 100, 400)};
    const auto seen{Everything()};
    EXPECT_EQ(seen.size(), 1u + 65u + 63u + 1u + 400u);
    for (const auto& [owner, count] : {std::pair{entity, 1}, std::pair{onCpu, 65}, std::pair{first, 63}, std::pair{second, 1}, std::pair{third, 400}}) {
        EXPECT_EQ(std::ranges::count(seen, owner), count);
    }
}

TEST_F(InstancedMeshesTest, TheLayersOfTheOwnerHideItsInstances) {
    const auto mesh{MakeMesh()};
    const auto hidden{AddInstances(mesh, {{0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}})};
    const auto shown{AddInstances(mesh, {{0.f, 0.f, 0.f}})};
    SetGpuPositions({{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}});
    const auto hiddenOnGpu{AddGpuInstances(mesh, 0, 1)};
    for (const auto owner : {hidden, hiddenOnGpu}) {
        Registry.emplace<HiddenInLayers>(owner, RenderLayers::Of({RenderLayer::ShadowCasters}));
    }
    EXPECT_THAT(Visible(Frustum{}, 0, RenderLayer::ShadowCasters), UnorderedElementsAre(shown));
    const auto counts{Scene->ReadCullingCounts(0)};
    EXPECT_EQ(counts.Instances, 1u);
    EXPECT_EQ(counts.KeptInstances, 1u);
    EXPECT_EQ(Everything().size(), 4u);
    EXPECT_EQ(Scene->ReadCullingCounts(0).Triangles, 8u) << "two triangles each";
}

TEST_F(InstancedMeshesTest, InstancesWhoseOwnerOrMeshIsGoneDoNoHarm) {
    const auto mesh{MakeMesh()};
    const auto entity{AddInstance(mesh)};
    const auto owner{AddInstances(mesh, {{0.f, 0.f, 0.f}})};
    Registry.destroy(owner);
    Instanced.Meshes.push_back({.Owner = owner, .Mesh = {}, .Material = mesh.Material.Value, .First = 0, .Count = 1});
    EXPECT_THAT(Everything(), UnorderedElementsAre(entity, owner));
}
