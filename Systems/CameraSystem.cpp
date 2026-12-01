#include "CameraSystem.h"

#include "Components/Camera/ViewFrustum.h"
#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"

void CameraSystem::Update(entt::registry& registry) {
    // TODO: this should be computed only if the camera has changed the world transform.
    registry.view<const ViewTransform, const Projection, ViewFrustum>().each([](const ViewTransform& viewTransform, const Projection& projection, ViewFrustum& viewFrustum) {
        viewFrustum.Value = FrustumUtils::FromMatrix(projection.Matrix * viewTransform.Value.ToMatrix());
    });
}
