#include "RenderPasses.h"

#pragma region Views

bool RenderPasses::IsViewpoint(const entt::registry& registry, const entt::entity entity) {
    return registry.valid(entity) && registry.all_of<ViewTransform, Projection>(entity);
}

Frustum RenderPasses::GetCullingFrustum(const entt::registry& registry, const View& view) {
    return FrustumUtils::FromMatrix(registry.get<Projection>(view.Viewpoint).Matrix * registry.get<ViewTransform>(view.Viewpoint).Value.ToMatrix());
}

void RenderPasses::CullAndBind(const entt::registry& registry, RenderContext& context, const View& view, const RenderLayer layer) {
    context.Scene.Cull(context.Scene.PrepareView(view.Output), GetCullingFrustum(registry, view), layer, context.Pipelines.Culling);
    BindCulled(context, view);
}

void RenderPasses::BindCulled(RenderContext& context, const View& view) {
    context.Scene.BindForDrawing(context.Scene.PrepareView(view.Output));
}

#pragma endregion
