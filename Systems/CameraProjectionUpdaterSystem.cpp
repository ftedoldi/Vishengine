#include "CameraProjectionUpdaterSystem.h"

#include "Components/Camera/Camera.h"
#include "Components/Projections.h"
#include "Components/RenderingComponents.h"

CameraProjectionUpdaterSystem::CameraProjectionUpdaterSystem(entt::registry& registry, entt::dispatcher& sceneDispatcher)
    : _registry{registry} {
    sceneDispatcher.sink<EditorEvents::ViewportResizedEvent>().connect<&CameraProjectionUpdaterSystem::_onViewportResized>(this);
}

void CameraProjectionUpdaterSystem::_onViewportResized(const EditorEvents::ViewportResizedEvent viewportResizedEvent) const {
    if (viewportResizedEvent.Width <= 0 || viewportResizedEvent.Height <= 0) {
        return;
    }
    const float aspectRatio{static_cast<float>(viewportResizedEvent.Width) / static_cast<float>(viewportResizedEvent.Height)};

    // Update the cameras rendering into the resized framebuffer.
    for (const auto [entity, renderTarget] : _registry.view<RenderTarget>().each()) {
        if (renderTarget.FramebufferHandle != viewportResizedEvent.Framebuffer || !_registry.valid(renderTarget.Viewpoint)) {
            continue;
        }
        if (auto* const camera{_registry.try_get<Camera>(renderTarget.Viewpoint)}) {
            camera->AspectRatio = aspectRatio;
            if (auto* const projection{_registry.try_get<Projection>(renderTarget.Viewpoint)}) {
                projection->Matrix = camera->GetProjectionMatrix();
            }
        }
    }
}
