#include "RenderPasses.h"

#include "RenderingComponents/ViewImages.h"

#include <utility>

#pragma region Targets

bool RenderPasses::IsViewpoint(const entt::registry& registry, const entt::entity entity) {
    return registry.valid(entity) && registry.all_of<ViewTransform, Projection>(entity);
}

void RenderPasses::BindFor(const Framebuffer& framebuffer, const RenderLayer layer) {
    switch (layer) {
        case RenderLayer::SceneMeshes:
            framebuffer.BindImage(VE::ViewImages::Light);
            return;
        case RenderLayer::ShadowCasters:
            // Only depths.
            framebuffer.BindWithoutClearing();
            return;
        case RenderLayer::DebugFrustumIntersections:
        case RenderLayer::DebugLines:
            framebuffer.BindImage(VE::ViewImages::Shown);
            return;
    }
    std::unreachable();
}

Frustum RenderPasses::GetCullingFrustum(const entt::registry& registry, const RenderTarget& target) {
    return FrustumUtils::FromMatrix(registry.get<Projection>(target.Viewpoint).Matrix * registry.get<ViewTransform>(target.Viewpoint).Value.ToMatrix());
}

void RenderPasses::CullAndBind(const entt::registry& registry, RenderContext& context, const RenderTarget& target, const RenderLayer layer) {
    const auto view{context.Scene.AcquireView()};
    context.Scene.Cull(view, GetCullingFrustum(registry, target), layer, context.Shaders.Culling);
    context.Scene.BindForDrawing(view);
}

#pragma endregion
