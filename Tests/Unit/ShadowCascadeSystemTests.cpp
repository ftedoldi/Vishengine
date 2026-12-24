// The shadow maps are around what the active camera sees, and do not tremble with it.

#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/ShadowCascade.h"
#include "Components/Projections.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"
#include "Core/Factories/LightFactory.h"
#include "Core/Factories/RenderTargetFactory.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"
#include "Support/GlmTesting.h"
#include "Support/SceneTesting.h"
#include "Systems/ShadowCascadeSystem.h"
#include "Systems/TransformSystem.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>

using VE::Scene::ShadowCascadeCount;
using VE::Scene::ShadowFade;
using VE::Scene::ShadowMapSize;

namespace {

class ShadowCascadeSystemTest : public testing::Test {
protected:
    ShadowCascadeSystemTest() {
        LightFactory::AddDirectionalLight(Registry, Light);
        for (uint32_t index{0}; index < ShadowCascadeCount; ++index) {
            Cascades[index] = RenderTargetFactory::CreateShadowMap(Registry, {.Light = Light, .Index = index}, {});
        }
        Registry.get<DirectionalLight>(Light).ShadowRange = Range;
    }

    // As in a frame. The camera has a field of view of 90 degrees, and a square view.
    void Update() {
        TransformSystem{}.Update(Registry);
        ShadowCascadeSystem::Update(Registry);
    }

    void Place(const entt::entity entity, const Transform& transform) {
        Registry.get<RelativeTransform>(entity).Value = transform;
        Registry.emplace_or_replace<TransformDirtyFlag>(entity);
    }

    // Where a point of the world is in the clip space of a map.
    [[nodiscard]] glm::vec3 InMap(const std::size_t index, const glm::vec3 point) const {
        return glm::vec3{Registry.get<Projection>(Cascades[index]).Matrix * glm::vec4{Registry.get<ViewTransform>(Cascades[index]).Value.TransformPosition(point), 1.f}};
    }

    // Whether a map has the point out of the border where its shadows fade.
    [[nodiscard]] bool HasWhole(const std::size_t index, const glm::vec3 point) const {
        const auto place{InMap(index, point)};
        constexpr float reach{1.f - ShadowFade};
        return std::abs(place.x) <= reach && std::abs(place.y) <= reach && place.z >= 0.f && place.z <= 1.f;
    }

    [[nodiscard]] bool IsInAMap(const glm::vec3 point) const {
        return std::ranges::any_of(std::array{0uz, 1uz, 2uz, 3uz}, [&](const std::size_t index) { return HasWhole(index, point); });
    }

    static constexpr float Range{80.f};

    entt::registry Registry{};
    entt::entity Light{Registry.create()};
    entt::entity Camera{SceneTesting::MakeActiveEditorCamera(Registry)};
    std::array<entt::entity, ShadowCascadeCount> Cascades{};
};

}

TEST_F(ShadowCascadeSystemTest, WhatTheCameraSeesUpToTheRangeIsInAMap) {
    std::mt19937 random{3};
    std::uniform_real_distribution<float> unit{-1.f, 1.f};
    for (int i{0}; i < 200; ++i) {
        const Transform camera{{100.f * unit(random), 20.f * unit(random), 100.f * unit(random)},
                               glm::normalize(glm::quat{unit(random), unit(random), unit(random), unit(random)})};
        Place(Camera, camera);
        Place(Light, Transform{glm::vec3{0.f}, glm::normalize(glm::quat{unit(random), unit(random), unit(random), unit(random)})});
        Update();
        for (int j{0}; j < 50; ++j) {
            const auto distance{0.1f + (Range - 0.1f) * std::abs(unit(random))};
            const glm::vec3 seen{unit(random) * distance, unit(random) * distance, -distance};
            ASSERT_TRUE(IsInAMap(camera.Position + camera.Rotation * seen)) << "at " << distance;
        }
    }
}

TEST_F(ShadowCascadeSystemTest, TheNearMapsAreFinerThanTheFarOnes) {
    Update();
    for (std::size_t index{1}; index < Cascades.size(); ++index) {
        const auto texelsOf{[&](const std::size_t i) { return Registry.get<Projection>(Cascades[i]).Matrix[0][0]; }};
        EXPECT_GT(texelsOf(index - 1), 1.5f * texelsOf(index)) << index;
    }
    // A map of the nearest things has texels of less than a centimeter.
    EXPECT_LT(2.f / (Registry.get<Projection>(Cascades[0]).Matrix[0][0] * static_cast<float>(ShadowMapSize)), 0.01f);
}

TEST_F(ShadowCascadeSystemTest, NothingIsInAMapBeyondTheRange) {
    Update();
    EXPECT_TRUE(IsInAMap({0.f, 0.f, -0.9f * Range}));
    EXPECT_FALSE(IsInAMap({0.f, 0.f, -4.f * Range}));
}

TEST_F(ShadowCascadeSystemTest, TurningTheCameraDoesNotChangeTheSizeOfTheMaps) {
    Update();
    const auto matricesOf{[&] {
        std::array<glm::mat4, ShadowCascadeCount> matrices{};
        std::ranges::transform(Cascades, matrices.begin(), [&](const entt::entity cascade) { return Registry.get<Projection>(cascade).Matrix; });
        return matrices;
    }};
    const auto before{matricesOf()};
    for (int i{1}; i < 20; ++i) {
        Place(Camera, Transform{{0.3f * static_cast<float>(i), 0.f, 0.f}, glm::angleAxis(0.3f * static_cast<float>(i), glm::normalize(glm::vec3{1.f, 2.f, 0.f}))});
        Update();
        EXPECT_EQ(matricesOf(), before);
    }
}

TEST_F(ShadowCascadeSystemTest, TheTexelsStayWhereTheyAreWhenTheCameraMoves) {
    // How far a point of the world is in its texel.
    const auto findInTexel{[&](const std::size_t index) {
        const auto texels{(glm::vec2{InMap(index, {1.f, 2.f, 3.f})} * 0.5f + 0.5f) * static_cast<float>(ShadowMapSize)};
        return texels - glm::floor(texels);
    }};
    Update();
    std::array<glm::vec2, ShadowCascadeCount> before{};
    for (std::size_t index{0}; index < before.size(); ++index) {
        before[index] = findInTexel(index);
    }
    std::mt19937 random{5};
    std::uniform_real_distribution<float> unit{-1.f, 1.f};
    for (int i{0}; i < 50; ++i) {
        Place(Camera, Transform{{3.f * unit(random), 3.f * unit(random), 3.f * unit(random)}, glm::normalize(glm::quat{unit(random), unit(random), unit(random), unit(random)})});
        Update();
        for (std::size_t index{0}; index < before.size(); ++index) {
            const auto moved{glm::abs(findInTexel(index) - before[index])};
            // From the end of a texel to the beginning of the next one is near too.
            const auto apart{glm::min(moved, 1.f - moved)};
            EXPECT_LT(std::max(apart.x, apart.y), 0.05f) << "map " << index;
        }
    }
}

TEST_F(ShadowCascadeSystemTest, WhatIsTowardsTheLightCastsItsShadowIntoTheView) {
    Update();
    const auto toLight{Registry.get<WorldTransform>(Light).Value.Rotation * glm::vec3{0.f, 0.f, 1.f}};
    const glm::vec3 seen{0.f, 0.f, -5.f};
    for (std::size_t index{0}; index < Cascades.size(); ++index) {
        if (HasWhole(index, seen)) {
            EXPECT_TRUE(HasWhole(index, seen + toLight * 0.9f * Range)) << index;
        }
    }
}

TEST_F(ShadowCascadeSystemTest, WithoutAnActiveCameraTheMapsStay) {
    Update();
    const auto before{Registry.get<ViewTransform>(Cascades[0]).Value};
    Registry.destroy(Camera);
    Place(Light, Transform{{5.f, 5.f, 5.f}});
    Update();
    EXPECT_TRANSFORM_NEAR(Registry.get<ViewTransform>(Cascades[0]).Value, before, 0.f);
}

TEST_F(ShadowCascadeSystemTest, WithoutTheirLightTheMapsStay) {
    Update();
    const auto before{Registry.get<ViewTransform>(Cascades[0]).Value};
    Registry.destroy(Light);
    Place(Camera, Transform{{50.f, 0.f, 0.f}});
    Update();
    EXPECT_TRANSFORM_NEAR(Registry.get<ViewTransform>(Cascades[0]).Value, before, 0.f);
}

TEST_F(ShadowCascadeSystemTest, OnlyTheDirectionOfTheLightCounts) {
    const auto rotation{glm::angleAxis(0.5f, glm::vec3{0.f, 1.f, 0.f})};
    Place(Light, Transform{glm::vec3{0.f}, rotation});
    Update();
    const auto before{Registry.get<ViewTransform>(Cascades[2]).Value};
    Place(Light, Transform{{30.f, 40.f, 50.f}, rotation, 7.f});
    Update();
    EXPECT_TRANSFORM_NEAR(Registry.get<ViewTransform>(Cascades[2]).Value, before, 1e-4f);
    EXPECT_EQ(Registry.get<ViewTransform>(Cascades[2]).Value.Scale, glm::vec3{1.f});
}

TEST(ShadowCascadeSystem, WorksWithoutLightsAndCameras) {
    entt::registry registry{};
    EXPECT_NO_FATAL_FAILURE(ShadowCascadeSystem::Update(registry));
}
