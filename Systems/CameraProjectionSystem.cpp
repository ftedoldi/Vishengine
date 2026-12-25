#include "CameraProjectionSystem.h"

#include "Components/Camera/Camera.h"
#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Resources/ViewportSizes.h"

void CameraProjectionSystem::Update(entt::registry& registry) {
    const auto* const viewportSizes{registry.ctx().find<const ViewportSizes>()};
    if (!viewportSizes) {
        return;
    }

    const auto cameras{registry.view<const Camera, Projection>()};
    registry.view<const View>().each([&](const View& view) {
        const auto size{viewportSizes->Sizes.find(view.Output)};
        // The viewpoint may have been deleted, or be a light.
        if (size == viewportSizes->Sizes.end() || size->second.x <= 0 || size->second.y <= 0 || !cameras.contains(view.Viewpoint)) {
            return;
        }
        const auto aspectRatio{static_cast<float>(size->second.x) / static_cast<float>(size->second.y)};
        auto [camera, projection]{cameras.get(view.Viewpoint)};
        projection.Matrix = camera.GetProjectionMatrix(aspectRatio);
    });
}
