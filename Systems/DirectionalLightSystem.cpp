#include "DirectionalLightSystem.h"

#include "Components/Camera/ActiveCameraTag.h"
#include "Components/Camera/Camera.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"
#include "Components/Transforms/WorldTransform.h"
#include "Coordinates/Transform.h"

#include <glm/gtc/matrix_transform.hpp>

void DirectionalLightSystem::Update(entt::registry& registry) {
    // TODO: maybe change with mainCameraTag or something like that
    const auto activeCameras{registry.view<const Camera, const WorldTransform, const ActiveCameraTag>()};
    for (const auto activeCamera : activeCameras) {
        const auto cameraPosition{activeCameras.get<const WorldTransform>(activeCamera).Value.Position};

        registry.view<const DirectionalLight, const WorldTransform, ViewTransform>().each([cameraPosition](const DirectionalLight& light, const WorldTransform& worldTransform, ViewTransform& viewTransform) {
            constexpr glm::vec3 localForward{0.f, 0.f, -1.f};
            const auto& rotation{worldTransform.Value.Rotation};
            // Step back against the light direction so the camera sits in the middle of the light's depth range.
            viewTransform.Value = Transform{cameraPosition - rotation * localForward * light.ShadowDistance, rotation}.Invert();
        });
    }

    registry.view<const DirectionalLight, Projection>().each([](const DirectionalLight& light, Projection& projection) {
        const auto halfExtent{light.ShadowHalfExtent};
        projection.Matrix = glm::ortho(-halfExtent, halfExtent, -halfExtent, halfExtent, light.ShadowNearPlane, light.ShadowFarPlane);
    });
}
