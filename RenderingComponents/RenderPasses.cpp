#include "RenderPasses.h"

#pragma region Targets

bool RenderPasses::IsViewpoint(const entt::registry& registry, const entt::entity entity) {
    return registry.valid(entity) && registry.all_of<ViewTransform, Projection>(entity);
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
