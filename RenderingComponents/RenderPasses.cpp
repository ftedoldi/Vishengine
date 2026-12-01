#include "RenderPasses.h"

#include "DataStructures/Frustum.h"

void RenderPasses::CullAndBind(const entt::registry& registry, RenderContext& context, const RenderTarget& target) {
    const auto viewpoint{IsViewpoint(registry, target.CullingViewpoint) ? target.CullingViewpoint : target.Viewpoint};
    const auto& viewTransform{registry.get<ViewTransform>(viewpoint).Value};
    const auto& projectionMatrix{registry.get<Projection>(viewpoint).Matrix};

    const auto view{context.Scene.AcquireView()};
    context.Scene.Cull(view, FrustumUtils::FromMatrix(projectionMatrix * viewTransform.ToMatrix()), *context.Shaders.GetShader(ShaderID::InstanceCulling));
    context.Scene.BindForDrawing(view);
}
