#include "CameraProjectionUpdaterSystem.h"

#include "Components/Camera/AspectRatio.h"
#include "Components/Camera/Camera.h"
#include "Components/Projections.h"
#include "Components/RenderingComponents.h"
#include "Resources/ViewportSizes.h"

namespace {

void UpdateAspectRatios(const ViewportSizes& viewportSizes, entt::registry& registry) {
    registry.view<const RenderTarget>().each([&](const RenderTarget& renderTarget) {
        const auto size{viewportSizes.Sizes.find(renderTarget.FramebufferHandle)};
        if (size == viewportSizes.Sizes.end() || size->second.x <= 0 || size->second.y <= 0 || !registry.valid(renderTarget.Viewpoint)) {
            return;
        }
        if (auto* const aspectRatio{registry.try_get<AspectRatio>(renderTarget.Viewpoint)}) {
            aspectRatio->Value = static_cast<float>(size->second.x) / static_cast<float>(size->second.y);
        }
    });
}

}

void CameraProjectionUpdaterSystem::Update(entt::registry& registry) {
    if (const auto* const viewportSizes{registry.ctx().find<const ViewportSizes>()}) {
        UpdateAspectRatios(*viewportSizes, registry);
    }

    registry.view<const Camera, const AspectRatio, Projection>().each([](const Camera& camera, const AspectRatio& aspectRatio, Projection& projection) {
        projection.Matrix = camera.GetProjectionMatrix(aspectRatio.Value);
    });
}
