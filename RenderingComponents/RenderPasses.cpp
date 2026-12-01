#include "RenderPasses.h"

Frustum RenderPasses::GetCullingFrustum(const entt::registry& registry, const RenderTarget& target) {
    const auto viewpoint{IsViewpoint(registry, target.CullingViewpoint) ? target.CullingViewpoint : target.Viewpoint};
    return FrustumUtils::FromMatrix(registry.get<Projection>(viewpoint).Matrix * registry.get<ViewTransform>(viewpoint).Value.ToMatrix());
}

void RenderPasses::CullAndBind(const entt::registry& registry, RenderContext& context, const RenderTarget& target) {
    const auto view{context.Scene.AcquireView()};
    context.Scene.Cull(view, GetCullingFrustum(registry, target), context.Shaders.Culling);
    context.Scene.BindForDrawing(view);
}
