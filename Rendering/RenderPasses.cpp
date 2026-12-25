#include "RenderPasses.h"

#pragma region Views

bool RenderPasses::IsViewpoint(const entt::registry& registry, const entt::entity entity) {
    return registry.valid(entity) && registry.all_of<ViewTransform, Projection>(entity);
}

Frustum RenderPasses::GetCullingFrustum(const entt::registry& registry, const View& view) {
    return FrustumUtils::FromMatrix(registry.get<Projection>(view.Viewpoint).Matrix * registry.get<ViewTransform>(view.Viewpoint).Value.ToMatrix());
}

void RenderPasses::CullAndBind(const entt::registry& registry, RenderContext& context, const View& view, const RenderLayer layer) {
    const auto viewNumber{context.Scene.AcquireView()};
    context.Scene.Cull(viewNumber, GetCullingFrustum(registry, view), layer, context.Pipelines.Culling);
    context.Scene.BindForDrawing(viewNumber);
}

#pragma endregion
