#include "DirectionalLightSystem.h"

#include "Components/Camera/ActiveCameraTag.h"
#include "Components/Camera/Camera.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"

#include <glm/gtc/matrix_transform.hpp>

void DirectionalLightSystem::Update(entt::registry& registry) {
    // TODO: maybe change with mainCameraTag or something like that
    const auto activeCameras{registry.view<const Camera, const WorldTransform, const ActiveCameraTag>()};
    for (const auto activeCamera : activeCameras) {
        const auto cameraPosition{activeCameras.get<const WorldTransform>(activeCamera).Value.Position};

        registry.view<const DirectionalLight, WorldTransform, ViewTransform>().each([cameraPosition](const DirectionalLight& light, WorldTransform& worldTransform, ViewTransform& viewTransform) {
            // TODO: this should be configurable
            constexpr glm::vec3 localForward{0.f, 0.f, -1.f};
            const auto direction{worldTransform.Value.Rotation * localForward};
            // Step back against the light direction so the camera sits in the middle of the light's depth range.
            worldTransform.Value.Position = cameraPosition - direction * light.ShadowDistance;
            viewTransform.Value = worldTransform.Value.Invert();
        });
    }

    registry.view<const DirectionalLight, Projection>().each([](const DirectionalLight& light, Projection& projection) {
        const auto halfExtent{light.ShadowHalfExtent};
        projection.Matrix = glm::ortho(-halfExtent, halfExtent, -halfExtent, halfExtent, light.ShadowNearPlane, light.ShadowFarPlane);
    });
}
