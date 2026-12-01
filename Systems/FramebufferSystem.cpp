#include "FramebufferSystem.h"

#include "Components/RenderingComponents.h"
#include "Platform/Framebuffer.h"
#include "RenderingComponents/RenderPasses.h"
#include "Resources/ViewportSizes.h"

void FramebufferSystem::Update(entt::registry& registry, RenderContext& context) {
    if (const auto* const viewportSizes{registry.ctx().find<const ViewportSizes>()}) {
        for (const auto& [framebufferID, size] : viewportSizes->Sizes) {
            // It does nothing when the size has not changed.
            context.Framebuffers.Resize(framebufferID, size.x, size.y);
        }
    }

    registry.view<const RenderTarget>().each([&](const RenderTarget& target) {
        // The last image stays in the targets that cannot be drawn.
        if (RenderPasses::IsViewpoint(registry, target.Viewpoint)) {
            context.Framebuffers.GetFramebuffer(target.FramebufferHandle)->Bind();
        }
    });
}
