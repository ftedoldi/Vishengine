#include "CameraSystem.h"

#include "Components/Camera/Camera.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"

void CameraSystem::Update(entt::registry& registry) {
    // TODO: this should be computed only if the camera has changed the world transform.
    const auto group{registry.group<Camera, ViewTransform, Projection>()};

    group.each([](Camera& camera, const ViewTransform& viewTransform, const Projection& projection) {
        camera.ViewFrustum = FrustumUtils::FromMatrix(projection.Matrix * viewTransform.Value.ToMatrix());
    });
}