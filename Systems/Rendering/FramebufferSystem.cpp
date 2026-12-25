#include "FramebufferSystem.h"

#include "Components/RenderingComponents.h"
#include "Platform/Gpu/Framebuffer.h"
#include "RenderingComponents/RenderPasses.h"
#include "Resources/ViewportSizes.h"

void FramebufferSystem::Update(const entt::registry& registry, RenderContext& context) {
    if (const auto* const viewportSizes{registry.ctx().find<const ViewportSizes>()}) {
        for (const auto& [framebuffer, size] : viewportSizes->Sizes) {
            // It does nothing when the size has not changed.
            context.Framebuffers.Resize(framebuffer, size.x, size.y);
        }
    }

    registry.view<const View>().each([&](const View& view) {
        // The last image stays in the views that cannot be drawn.
        const auto* const framebuffer{context.Framebuffers.Get(view.Output)};
        if (framebuffer && RenderPasses::IsViewpoint(registry, view.Viewpoint)) {
            framebuffer->Bind();
        }
    });
}
