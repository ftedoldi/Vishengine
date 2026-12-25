#include "AssetStores/Handle.h"
#include "Components/Camera/ActiveCameraTag.h"
#include "Components/Camera/Camera.h"
#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/ProjectionUtils.h"
#include "Coordinates/Transform.h"
#include "DataStructures/Box.h"
#include "DataStructures/Frustum.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Shaders/GlslShaders/Common/DepthRange.h"
#include "Support/GlmTesting.h"
#include "Support/SceneTesting.h"

#include "Camera/CameraFactory.h"
#include "Editor/EditorCameraFactory.h"
#include "Editor/Components/EditorCameraTag.h"
#include "Editor/Components/FlySpeed.h"
#include "Components/Camera/GameCameraTag.h"
#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/ViewTransform.h"
#include "Debug/Components/DebugView.h"
#include "Debug/Rendering/DebugPasses.h"
#include "Rendering/RenderPasses.h"
#include "Resources/ViewportSizes.h"
#include "Systems/CameraProjectionSystem.h"
#include "Systems/TransformSystem.h"

#include <entt/entt.hpp>
#include <gtest/gtest.h>

#include <cmath>

namespace {

Camera MakeCamera(const float fov, const float nearPlane, const float farPlane) {
    return Camera{.FovDegrees = fov, .NearPlaneZDistance = nearPlane, .FarPlaneZDistance = farPlane};
}

bool IsFinite(const glm::mat4& matrix) {
    for (int i{0}; i < 16; ++i) {
        if (!std::isfinite(matrix[i / 4][i % 4])) {
            return false;
        }
    }
    return true;
}

}

// ---------------------------------------------------------------------------------------------------------------------
// Camera
// ---------------------------------------------------------------------------------------------------------------------

TEST(Camera, ProjectionMatrixUsesFovInDegrees) {
    const auto camera{MakeCamera(60.f, 0.1f, 100.f)};
    EXPECT_MAT4_NEAR(camera.GetProjectionMatrix(16.f / 9.f), ProjectionUtils::MakePerspective(glm::radians(60.f), 16.f / 9.f, 0.1f, 100.f), 1e-5f);
}

TEST(Camera, ProjectionMapsTheClipPlanesToTheDepthRange) {
    const auto projection{MakeCamera(60.f, 1.f, 50.f).GetProjectionMatrix(1.f)};
    const auto nearPoint{projection * glm::vec4{0.f, 0.f, -1.f, 1.f}};
    const auto farPoint{projection * glm::vec4{0.f, 0.f, -50.f, 1.f}};
    EXPECT_NEAR(nearPoint.z / nearPoint.w, VE::DepthRange::NearestDepth, 1e-4f);
    EXPECT_NEAR(farPoint.z / farPoint.w, VE::DepthRange::FarthestDepth, 1e-4f);
}

struct DegenerateCamera {
    const char* Name{};
    float Fov{};
    float AspectRatio{};
    float NearPlane{};
    float FarPlane{};
};

class DegenerateCameras : public testing::TestWithParam<DegenerateCamera> {};

TEST_P(DegenerateCameras, StillProduceAFiniteProjection) {
    const auto& [name, fov, aspectRatio, nearPlane, farPlane]{GetParam()};
    EXPECT_TRUE(IsFinite(MakeCamera(fov, nearPlane, farPlane).GetProjectionMatrix(aspectRatio)));
}

INSTANTIATE_TEST_SUITE_P(Camera, DegenerateCameras,
                         testing::Values(DegenerateCamera{"AllZero", 0.f, 0.f, 0.f, 0.f},
                                         DegenerateCamera{"ZeroFov", 0.f, 1.f, 0.1f, 100.f},
                                         DegenerateCamera{"HugeFov", 360.f, 1.f, 0.1f, 100.f},
                                         DegenerateCamera{"NegativeAspectRatio", 60.f, -1.f, 0.1f, 100.f},
                                         DegenerateCamera{"NegativeNearPlane", 60.f, 1.f, -1.f, 100.f},
                                         DegenerateCamera{"FarBeforeNear", 60.f, 1.f, 10.f, 1.f},
                                         DegenerateCamera{"NearEqualsFar", 60.f, 1.f, 1.f, 1.f}),
                         [](const auto& info) { return std::string{info.param.Name}; });

// ---------------------------------------------------------------------------------------------------------------------
// CameraFactory
// ---------------------------------------------------------------------------------------------------------------------

TEST(CameraFactory, EditorCameraHasEverythingTheSystemsNeed) {
    entt::registry registry{};
    const auto camera{EditorCameraFactory::CreateEditorCamera(registry, {1.f, 2.f, 3.f}, {.FovDegrees = 45.f, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = 300.f}, 1.5f)};

    EXPECT_TRUE((registry.all_of<Camera, EditorCameraTag, FlySpeed, TransformDirtyFlag, Relationship, RelativeTransform, WorldTransform, ViewTransform, Projection>(camera)));
    EXPECT_FALSE(registry.all_of<GameCameraTag>(camera));
    EXPECT_FALSE(registry.all_of<ActiveCameraTag>(camera));
}

TEST(CameraFactory, GameCameraIsTaggedAsSuch) {
    entt::registry registry{};
    const auto camera{CameraFactory::CreateGameCamera(registry, glm::vec3{0.f}, {.FovDegrees = 45.f, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = 300.f}, 1.f)};
    EXPECT_TRUE((registry.all_of<Camera, GameCameraTag>(camera)));
    EXPECT_FALSE((registry.any_of<EditorCameraTag, FlySpeed>(camera)));
}

TEST(CameraFactory, StoresTheParameters) {
    entt::registry registry{};
    const auto entity{EditorCameraFactory::CreateEditorCamera(registry, {1.f, 2.f, 3.f}, {.FovDegrees = 45.f, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = 300.f}, 1.5f)};
    const auto& camera{registry.get<Camera>(entity)};
    EXPECT_EQ(camera.FovDegrees, 45.f);
    EXPECT_EQ(camera.NearPlaneZDistance, 0.1f);
    EXPECT_EQ(camera.FarPlaneZDistance, 300.f);
    EXPECT_VEC3_NEAR(registry.get<RelativeTransform>(entity).Value.Position, glm::vec3(1.f, 2.f, 3.f), 0.f);
}

TEST(CameraFactory, LooksForward) {
    entt::registry registry{};
    const auto entity{EditorCameraFactory::CreateEditorCamera(registry, glm::vec3{0.f}, {.FovDegrees = 45.f, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = 300.f}, 1.f)};
    const auto& rotation{registry.get<RelativeTransform>(entity).Value.Rotation};
    EXPECT_VEC3_NEAR(rotation * glm::vec3(0.f, 0.f, -1.f), glm::vec3(0.f, 0.f, -1.f), 1e-5f);
}

TEST(CameraFactory, PerspectiveProjectionMatchesTheCamera) {
    entt::registry registry{};
    const auto entity{EditorCameraFactory::CreateEditorCamera(registry, glm::vec3{0.f}, {.FovDegrees = 70.f, .NearPlaneZDistance = 0.5f, .FarPlaneZDistance = 200.f}, 1.5f)};
    EXPECT_MAT4_NEAR(registry.get<Projection>(entity).Matrix, registry.get<Camera>(entity).GetProjectionMatrix(1.5f), 1e-5f);
}

TEST(CameraFactory, OrthographicProjection) {
    entt::registry registry{};
    const auto entity{CameraFactory::CreateGameCamera(registry, glm::vec3{0.f}, {.Type = CameraType::Orthographic, .FovDegrees = 45.f, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = 300.f}, 1.f)};
    EXPECT_MAT4_NEAR(registry.get<Projection>(entity).Matrix, ProjectionUtils::MakeOrthographic(0.f, 1.f, 0.f, 1.f, 0.1f, 300.f), 1e-5f);
}

// ---------------------------------------------------------------------------------------------------------------------
// The frustum of what a camera sees
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class CullingFrustumTest : public testing::Test {
protected:
    // The camera has a 90 degrees FOV and a square aspect: at distance d the view is 2d x 2d.
    void SetUpCamera(const Transform& transform) {
        Entity = EditorCameraFactory::CreateEditorCamera(Registry, glm::vec3{0.f}, {.FovDegrees = 90.f, .NearPlaneZDistance = 1.f, .FarPlaneZDistance = 100.f}, 1.f);
        Registry.get<RelativeTransform>(Entity).Value = transform;
        TransformSystem{}.Init(Registry);
        SeenView.Viewpoint = Entity;
    }

    bool IsVisible(const glm::vec3 position, const float halfWidth = 0.1f) {
        return FrustumUtils::IntersectsFrustum(Box::FromCenterHalfExtents(position, glm::vec3{halfWidth}), RenderPasses::GetCullingFrustum(Registry, SeenView));
    }

    entt::registry Registry{};
    entt::entity Entity{};
    View SeenView{};
};

}

TEST_F(CullingFrustumTest, SeesWhatIsInFront) {
    SetUpCamera(Transform{});
    EXPECT_TRUE(IsVisible({0.f, 0.f, -10.f}));
    EXPECT_FALSE(IsVisible({0.f, 0.f, 10.f})) << "behind";
}

TEST_F(CullingFrustumTest, CullsBeyondEveryPlane) {
    SetUpCamera(Transform{});
    EXPECT_TRUE(IsVisible({9.5f, 0.f, -10.f}));
    EXPECT_FALSE(IsVisible({10.5f, 0.f, -10.f})) << "right";
    EXPECT_TRUE(IsVisible({-9.5f, 0.f, -10.f}));
    EXPECT_FALSE(IsVisible({-10.5f, 0.f, -10.f})) << "left";
    EXPECT_TRUE(IsVisible({0.f, 9.5f, -10.f}));
    EXPECT_FALSE(IsVisible({0.f, 10.5f, -10.f})) << "top";
    EXPECT_TRUE(IsVisible({0.f, -9.5f, -10.f}));
    EXPECT_FALSE(IsVisible({0.f, -10.5f, -10.f})) << "bottom";
    EXPECT_TRUE(IsVisible({0.f, 0.f, -1.2f}));
    EXPECT_FALSE(IsVisible({0.f, 0.f, -0.5f})) << "near";
    EXPECT_TRUE(IsVisible({0.f, 0.f, -99.f}));
    EXPECT_FALSE(IsVisible({0.f, 0.f, -101.f})) << "far";
}

TEST_F(CullingFrustumTest, PlanesAreNormalized) {
    SetUpCamera(Transform{{1.f, 2.f, 3.f}, glm::angleAxis(0.7f, glm::normalize(glm::vec3{1.f, 1.f, 0.f}))});
    for (const auto& plane : RenderPasses::GetCullingFrustum(Registry, SeenView).Planes) {
        EXPECT_NEAR(glm::length(plane.Normal), 1.f, 1e-5f);
    }
}

TEST_F(CullingFrustumTest, FollowsTheCameraPosition) {
    SetUpCamera(Transform{{100.f, 0.f, 0.f}});
    EXPECT_TRUE(IsVisible({100.f, 0.f, -10.f}));
    EXPECT_FALSE(IsVisible({0.f, 0.f, -10.f}));
}

TEST_F(CullingFrustumTest, FollowsTheCameraRotation) {
    // Turned 90 degrees to the left: it looks down -X.
    SetUpCamera(Transform{glm::vec3{0.f}, glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 1.f, 0.f})});
    EXPECT_TRUE(IsVisible({-10.f, 0.f, 0.f}));
    EXPECT_FALSE(IsVisible({10.f, 0.f, 0.f}));
    EXPECT_FALSE(IsVisible({0.f, 0.f, -10.f}));
}

TEST_F(CullingFrustumTest, TheShownOneIsTheOneOfTheDebugView) {
    SetUpCamera(Transform{{100.f, 0.f, 0.f}});
    const auto shown{Entity};
    SetUpCamera(Transform{});
    const auto viewEntity{Registry.create()};
    const auto isShown{[&](const glm::vec3 position) {
        return FrustumUtils::IntersectsFrustum(Box::FromCenterHalfExtents(position, glm::vec3{0.1f}), VE::DebugPasses::GetShownCullingFrustum(Registry, viewEntity, SeenView));
    }};
    EXPECT_TRUE(isShown({0.f, 0.f, -10.f})) << "without a DebugView, the one of the viewpoint";

    Registry.emplace<DebugView>(viewEntity, DebugView{.ShownCullingViewpoint = shown});
    EXPECT_TRUE(isShown({100.f, 0.f, -10.f}));
    EXPECT_FALSE(isShown({0.f, 0.f, -10.f}));
    EXPECT_TRUE(IsVisible({0.f, 0.f, -10.f})) << "it does not change what the view culls";

    Registry.destroy(shown);
    EXPECT_TRUE(isShown({0.f, 0.f, -10.f})) << "the one of the viewpoint";
}

TEST_F(CullingFrustumTest, TheShownViewDrawsTheSceneFromTheShownViewpoint) {
    SetUpCamera(Transform{{100.f, 0.f, 0.f}});
    const auto shown{Entity};
    SetUpCamera(Transform{});
    const auto debugEntity{Registry.create()};
    Registry.emplace<DebugView>(debugEntity, DebugView{.ShownCullingViewpoint = shown});
    EXPECT_EQ(VE::DebugPasses::FindShownView(Registry, debugEntity, SeenView), nullptr) << "nobody draws from there";
    Registry.emplace<View>(Registry.create()).Viewpoint = shown;
    EXPECT_EQ(VE::DebugPasses::FindShownView(Registry, debugEntity, SeenView), nullptr) << "not the scene";
    auto& view{Registry.emplace<View>(Registry.create())};
    view.Viewpoint = shown;
    view.Layers.Add(RenderLayer::SceneMeshes);
    EXPECT_EQ(VE::DebugPasses::FindShownView(Registry, debugEntity, SeenView), &Registry.get<const View>(Registry.view<View>().front()))
        << "the last one made is the first that is found";
}

// ---------------------------------------------------------------------------------------------------------------------
// CameraProjectionSystem
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class CameraProjectionTest : public testing::Test {
protected:
    static constexpr Handle<Framebuffer> MainView{0, 1};
    static constexpr Handle<Framebuffer> DebugView{1, 1};
    static constexpr Handle<Framebuffer> ShadowMap{2, 1};

    entt::entity MakeCameraRenderingInto(const Handle<Framebuffer> framebuffer) {
        const auto camera{CameraFactory::CreateGameCamera(Registry, glm::vec3{0.f}, {.FovDegrees = 60.f, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = 100.f}, 1.f)};
        auto& view{Registry.emplace<View>(Registry.create())};
        view.Output = framebuffer;
        view.Viewpoint = camera;
        return camera;
    }

    void Resize(const Handle<Framebuffer> framebuffer, const int32_t width, const int32_t height) {
        Registry.ctx().emplace<ViewportSizes>().Sizes[framebuffer] = {width, height};
        CameraProjectionSystem::Update(Registry);
    }

    entt::registry Registry{};
};

}

TEST_F(CameraProjectionTest, FollowsTheSizeOfTheViewport) {
    const auto camera{MakeCameraRenderingInto(MainView)};
    Resize(MainView, 1600, 900);
    EXPECT_MAT4_NEAR(Registry.get<Projection>(camera).Matrix, ProjectionUtils::MakePerspective(glm::radians(60.f), 16.f / 9.f, 0.1f, 100.f), 1e-5f);
}

TEST_F(CameraProjectionTest, OnlyAffectsCamerasRenderingIntoThatFramebuffer) {
    const auto main{MakeCameraRenderingInto(MainView)};
    const auto debug{MakeCameraRenderingInto(DebugView)};
    Resize(DebugView, 200, 100);
    EXPECT_MAT4_NEAR(Registry.get<Projection>(main).Matrix, Registry.get<Camera>(main).GetProjectionMatrix(1.f), 1e-5f);
    EXPECT_MAT4_NEAR(Registry.get<Projection>(debug).Matrix, Registry.get<Camera>(debug).GetProjectionMatrix(2.f), 1e-5f);
}

TEST_F(CameraProjectionTest, IgnoresEmptySizes) {
    const auto camera{MakeCameraRenderingInto(MainView)};
    Resize(MainView, 0, 100);
    Resize(MainView, 100, 0);
    Resize(MainView, -100, 100);
    EXPECT_MAT4_NEAR(Registry.get<Projection>(camera).Matrix, Registry.get<Camera>(camera).GetProjectionMatrix(1.f), 1e-5f);
}

TEST_F(CameraProjectionTest, FollowsTheSettingsOfTheCamera) {
    const auto camera{MakeCameraRenderingInto(MainView)};
    Resize(MainView, 100, 100);
    Registry.get<Camera>(camera).FovDegrees = 30.f;
    CameraProjectionSystem::Update(Registry);
    EXPECT_MAT4_NEAR(Registry.get<Projection>(camera).Matrix, ProjectionUtils::MakePerspective(glm::radians(30.f), 1.f, 0.1f, 100.f), 1e-5f);
}

TEST_F(CameraProjectionTest, OrthographicCamerasStayOrthographic) {
    const auto camera{MakeCameraRenderingInto(MainView)};
    Registry.get<Camera>(camera).Type = CameraType::Orthographic;
    Resize(MainView, 200, 100);
    EXPECT_MAT4_NEAR(Registry.get<Projection>(camera).Matrix, ProjectionUtils::MakeOrthographic(0.f, 1.f, 0.f, 1.f, 0.1f, 100.f), 1e-6f);
}

TEST_F(CameraProjectionTest, CamerasThatAreNotShownKeepTheirProjection) {
    const auto camera{MakeCameraRenderingInto(MainView)};
    const auto projection{Registry.get<Projection>(camera).Matrix};
    Registry.get<Camera>(camera).FovDegrees = 30.f;
    EXPECT_NO_FATAL_FAILURE(CameraProjectionSystem::Update(Registry)) << "without the sizes";
    Resize(DebugView, 200, 100);
    EXPECT_MAT4_NEAR(Registry.get<Projection>(camera).Matrix, projection, 0.f);
    Resize(MainView, 200, 100);
    EXPECT_MAT4_NEAR(Registry.get<Projection>(camera).Matrix, Registry.get<Camera>(camera).GetProjectionMatrix(2.f), 1e-5f);
}

TEST_F(CameraProjectionTest, IgnoresViewsWithoutAViewpoint) {
    Registry.emplace<View>(Registry.create()).Output = MainView;
    EXPECT_NO_FATAL_FAILURE(Resize(MainView, 100, 100));
}

TEST_F(CameraProjectionTest, WorksWithoutCameras) {
    EXPECT_NO_FATAL_FAILURE(Resize(MainView, 100, 100));
}

TEST_F(CameraProjectionTest, IgnoresDeletedViewpoints) {
    const auto camera{MakeCameraRenderingInto(MainView)};
    Registry.destroy(camera);
    EXPECT_NO_FATAL_FAILURE(Resize(MainView, 100, 100));
}

TEST_F(CameraProjectionTest, IgnoresViewpointsThatAreNotCameras) {
    const auto light{Registry.create()};
    Registry.emplace<Projection>(light).Matrix = glm::mat4{3.f};
    auto& view{Registry.emplace<View>(Registry.create())};
    view.Output = ShadowMap;
    view.Viewpoint = light;

    Resize(ShadowMap, 100, 50);

    EXPECT_MAT4_NEAR(Registry.get<Projection>(light).Matrix, glm::mat4{3.f}, 0.f);
}
