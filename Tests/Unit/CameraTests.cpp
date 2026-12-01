#include "Support/GlmTesting.h"
#include "Support/SceneTesting.h"

#include "Camera/CameraFactory.h"
#include "Components/Camera/EditorCameraTag.h"
#include "Components/Camera/GameCameraTag.h"
#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Components/Transforms/ViewTransform.h"
#include "Resources/ViewportSizes.h"
#include "Systems/CameraProjectionUpdaterSystem.h"
#include "Systems/CameraSystem.h"
#include "Systems/TransformSystem.h"

#include <entt/entt.hpp>
#include <gtest/gtest.h>

#include <cmath>

namespace {

Camera MakeCamera(const float fov, const float aspectRatio, const float nearPlane, const float farPlane) {
    Camera camera{};
    camera.FOV = fov;
    camera.AspectRatio = aspectRatio;
    camera.NearPlaneZDistance = nearPlane;
    camera.FarPlaneZDistance = farPlane;
    return camera;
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

TEST(Camera, DefaultOrientation) {
    const Camera camera{};
    EXPECT_VEC3_NEAR(camera.Up, glm::vec3(0.f, 1.f, 0.f), 0.f);
    EXPECT_VEC3_NEAR(camera.Front, glm::vec3(0.f, 0.f, -1.f), 0.f);
}

TEST(Camera, ProjectionMatrixUsesFovInDegrees) {
    const auto camera{MakeCamera(60.f, 16.f / 9.f, 0.1f, 100.f)};
    EXPECT_MAT4_NEAR(camera.GetProjectionMatrix(), glm::perspective(glm::radians(60.f), 16.f / 9.f, 0.1f, 100.f), 1e-5f);
}

TEST(Camera, ProjectionMapsTheClipPlanesToTheDepthRange) {
    const auto projection{MakeCamera(60.f, 1.f, 1.f, 50.f).GetProjectionMatrix()};
    const auto nearPoint{projection * glm::vec4{0.f, 0.f, -1.f, 1.f}};
    const auto farPoint{projection * glm::vec4{0.f, 0.f, -50.f, 1.f}};
    EXPECT_NEAR(nearPoint.z / nearPoint.w, -1.f, 1e-4f);
    EXPECT_NEAR(farPoint.z / farPoint.w, 1.f, 1e-4f);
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
    EXPECT_TRUE(IsFinite(MakeCamera(fov, aspectRatio, nearPlane, farPlane).GetProjectionMatrix()));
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
    const auto camera{CameraFactory::CreateEditorCamera(registry, {1.f, 2.f, 3.f}, 45.f, 1.5f, 0.1f, 300.f, CameraType::Perspective)};

    EXPECT_TRUE((registry.all_of<Camera, EditorCameraTag, TransformDirtyFlag, Relationship, RelativeTransform, WorldTransform, ViewTransform, Projection>(camera)));
    EXPECT_FALSE(registry.all_of<GameCameraTag>(camera));
    EXPECT_FALSE(registry.all_of<ActiveCameraTag>(camera));
}

TEST(CameraFactory, GameCameraIsTaggedAsSuch) {
    entt::registry registry{};
    const auto camera{CameraFactory::CreateGameCamera(registry, glm::vec3{0.f}, 45.f, 1.f, 0.1f, 300.f, CameraType::Perspective)};
    EXPECT_TRUE((registry.all_of<Camera, GameCameraTag>(camera)));
    EXPECT_FALSE(registry.all_of<EditorCameraTag>(camera));
}

TEST(CameraFactory, StoresTheParameters) {
    entt::registry registry{};
    const auto entity{CameraFactory::CreateEditorCamera(registry, {1.f, 2.f, 3.f}, 45.f, 1.5f, 0.1f, 300.f, CameraType::Perspective)};
    const auto& camera{registry.get<Camera>(entity)};
    EXPECT_EQ(camera.FOV, 45.f);
    EXPECT_EQ(camera.AspectRatio, 1.5f);
    EXPECT_EQ(camera.NearPlaneZDistance, 0.1f);
    EXPECT_EQ(camera.FarPlaneZDistance, 300.f);
    EXPECT_VEC3_NEAR(registry.get<RelativeTransform>(entity).Value.Position, glm::vec3(1.f, 2.f, 3.f), 0.f);
}

TEST(CameraFactory, LooksForward) {
    entt::registry registry{};
    const auto entity{CameraFactory::CreateEditorCamera(registry, glm::vec3{0.f}, 45.f, 1.f, 0.1f, 300.f, CameraType::Perspective)};
    const auto& rotation{registry.get<RelativeTransform>(entity).Value.Rotation};
    EXPECT_VEC3_NEAR(rotation * glm::vec3(0.f, 0.f, -1.f), glm::vec3(0.f, 0.f, -1.f), 1e-5f);
}

TEST(CameraFactory, PerspectiveProjectionMatchesTheCamera) {
    entt::registry registry{};
    const auto entity{CameraFactory::CreateEditorCamera(registry, glm::vec3{0.f}, 70.f, 1.5f, 0.5f, 200.f, CameraType::Perspective)};
    EXPECT_MAT4_NEAR(registry.get<Projection>(entity).Matrix, registry.get<Camera>(entity).GetProjectionMatrix(), 1e-5f);
}

TEST(CameraFactory, OrthographicProjection) {
    entt::registry registry{};
    const auto entity{CameraFactory::CreateGameCamera(registry, glm::vec3{0.f}, 45.f, 1.f, 0.1f, 300.f, CameraType::Orthographic)};
    EXPECT_MAT4_NEAR(registry.get<Projection>(entity).Matrix, glm::ortho(0.f, 1.f, 0.f, 1.f, 0.1f, 300.f), 1e-5f);
}

// ---------------------------------------------------------------------------------------------------------------------
// CameraSystem: extraction of the view frustum
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class CameraSystemTest : public testing::Test {
protected:
    // The camera has a 90 degrees FOV and a square aspect: at distance d the view is 2d x 2d.
    void SetUpCamera(const Transform& transform) {
        Entity = CameraFactory::CreateEditorCamera(Registry, glm::vec3{0.f}, 90.f, 1.f, 1.f, 100.f, CameraType::Perspective);
        Registry.get<RelativeTransform>(Entity).Value = transform;
        TransformSystem{}.Init(Registry);
        CameraSystem::Update(Registry);
    }

    bool IsVisible(const glm::vec3 position, const float halfWidth = 0.1f) {
        return FrustumUtils::IntersectsFrustum(Box::FromCenterHalfWidth(position, glm::vec3{halfWidth}), Registry.get<Camera>(Entity).ViewFrustum);
    }

    entt::registry Registry{};
    entt::entity Entity{};
};

}

TEST_F(CameraSystemTest, SeesWhatIsInFront) {
    SetUpCamera(Transform{});
    EXPECT_TRUE(IsVisible({0.f, 0.f, -10.f}));
    EXPECT_FALSE(IsVisible({0.f, 0.f, 10.f})) << "behind";
}

TEST_F(CameraSystemTest, CullsBeyondEveryPlane) {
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

TEST_F(CameraSystemTest, PlanesAreNormalized) {
    SetUpCamera(Transform{{1.f, 2.f, 3.f}, glm::angleAxis(0.7f, glm::normalize(glm::vec3{1.f, 1.f, 0.f}))});
    for (const auto& plane : Registry.get<Camera>(Entity).ViewFrustum.Planes) {
        EXPECT_NEAR(glm::length(plane.Normal), 1.f, 1e-5f);
    }
}

TEST_F(CameraSystemTest, FollowsTheCameraPosition) {
    SetUpCamera(Transform{{100.f, 0.f, 0.f}});
    EXPECT_TRUE(IsVisible({100.f, 0.f, -10.f}));
    EXPECT_FALSE(IsVisible({0.f, 0.f, -10.f}));
}

TEST_F(CameraSystemTest, FollowsTheCameraRotation) {
    // Turned 90 degrees to the left: it looks down -X.
    SetUpCamera(Transform{glm::vec3{0.f}, glm::angleAxis(glm::radians(90.f), glm::vec3{0.f, 1.f, 0.f})});
    EXPECT_TRUE(IsVisible({-10.f, 0.f, 0.f}));
    EXPECT_FALSE(IsVisible({10.f, 0.f, 0.f}));
    EXPECT_FALSE(IsVisible({0.f, 0.f, -10.f}));
}

// ---------------------------------------------------------------------------------------------------------------------
// CameraProjectionUpdaterSystem
// ---------------------------------------------------------------------------------------------------------------------

namespace {

class CameraProjectionUpdaterTest : public testing::Test {
protected:
    entt::entity MakeCameraRenderingInto(const FramebufferID framebuffer) {
        const auto camera{CameraFactory::CreateGameCamera(Registry, glm::vec3{0.f}, 60.f, 1.f, 0.1f, 100.f, CameraType::Perspective)};
        auto& renderTarget{Registry.emplace<RenderTarget>(Registry.create())};
        renderTarget.FramebufferHandle = framebuffer;
        renderTarget.Viewpoint = camera;
        return camera;
    }

    void Resize(const FramebufferID framebuffer, const int32_t width, const int32_t height) {
        Registry.ctx().emplace<ViewportSizes>().Sizes[framebuffer] = {width, height};
        CameraProjectionUpdaterSystem::Update(Registry);
    }

    entt::registry Registry{};
};

}

TEST_F(CameraProjectionUpdaterTest, UpdatesTheAspectRatioAndTheProjection) {
    const auto camera{MakeCameraRenderingInto(FramebufferID::Main)};
    Resize(FramebufferID::Main, 1600, 900);
    EXPECT_FLOAT_EQ(Registry.get<Camera>(camera).AspectRatio, 16.f / 9.f);
    EXPECT_MAT4_NEAR(Registry.get<Projection>(camera).Matrix, glm::perspective(glm::radians(60.f), 16.f / 9.f, 0.1f, 100.f), 1e-5f);
}

TEST_F(CameraProjectionUpdaterTest, OnlyAffectsCamerasRenderingIntoThatFramebuffer) {
    const auto main{MakeCameraRenderingInto(FramebufferID::Main)};
    const auto debug{MakeCameraRenderingInto(FramebufferID::FrustumDebugView)};
    Resize(FramebufferID::FrustumDebugView, 200, 100);
    EXPECT_FLOAT_EQ(Registry.get<Camera>(main).AspectRatio, 1.f);
    EXPECT_FLOAT_EQ(Registry.get<Camera>(debug).AspectRatio, 2.f);
}

TEST_F(CameraProjectionUpdaterTest, IgnoresEmptySizes) {
    const auto camera{MakeCameraRenderingInto(FramebufferID::Main)};
    Resize(FramebufferID::Main, 0, 100);
    Resize(FramebufferID::Main, 100, 0);
    Resize(FramebufferID::Main, -100, 100);
    EXPECT_FLOAT_EQ(Registry.get<Camera>(camera).AspectRatio, 1.f);
}

TEST_F(CameraProjectionUpdaterTest, FollowsTheSettingsOfTheCamera) {
    const auto camera{MakeCameraRenderingInto(FramebufferID::Main)};
    Registry.get<Camera>(camera).FOV = 30.f;
    CameraProjectionUpdaterSystem::Update(Registry);
    EXPECT_MAT4_NEAR(Registry.get<Projection>(camera).Matrix, glm::perspective(glm::radians(30.f), 1.f, 0.1f, 100.f), 1e-5f);
}

TEST_F(CameraProjectionUpdaterTest, OrthographicCamerasStayOrthographic) {
    const auto camera{MakeCameraRenderingInto(FramebufferID::Main)};
    Registry.get<Camera>(camera).Type = CameraType::Orthographic;
    Resize(FramebufferID::Main, 200, 100);
    EXPECT_MAT4_NEAR(Registry.get<Projection>(camera).Matrix, glm::ortho(0.f, 1.f, 0.f, 1.f, 0.1f, 100.f), 1e-6f);
}

TEST_F(CameraProjectionUpdaterTest, WorksWithoutCameras) {
    EXPECT_NO_FATAL_FAILURE(Resize(FramebufferID::Main, 100, 100));
}

TEST_F(CameraProjectionUpdaterTest, IgnoresDeletedViewpoints) {
    const auto camera{MakeCameraRenderingInto(FramebufferID::Main)};
    Registry.destroy(camera);
    EXPECT_NO_FATAL_FAILURE(Resize(FramebufferID::Main, 100, 100));
}

TEST_F(CameraProjectionUpdaterTest, IgnoresViewpointsThatAreNotCameras) {
    const auto light{Registry.create()};
    Registry.emplace<Projection>(light).Matrix = glm::mat4{3.f};
    auto& renderTarget{Registry.emplace<RenderTarget>(Registry.create())};
    renderTarget.FramebufferHandle = FramebufferID::Shadow;
    renderTarget.Viewpoint = light;

    Resize(FramebufferID::Shadow, 100, 50);

    EXPECT_MAT4_NEAR(Registry.get<Projection>(light).Matrix, glm::mat4{3.f}, 0.f);
}
