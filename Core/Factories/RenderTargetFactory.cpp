#include "RenderTargetFactory.h"

#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"

#pragma region Render targets

entt::entity RenderTargetFactory::CreateView(entt::registry& registry, const entt::entity viewpoint, const Handle<Framebuffer> output,
                                             const std::initializer_list<RenderLayer> otherLayers) {
    auto layers{RenderLayers::Of(otherLayers)};
    layers.Add(RenderLayer::SceneMeshes);

    const auto entity{registry.create()};
    registry.emplace<RenderTarget>(entity, RenderTarget{.Output = output, .Viewpoint = viewpoint, .Layers = layers});
    registry.emplace<LitPassTag>(entity);
    return entity;
}

entt::entity RenderTargetFactory::CreateShadowMap(entt::registry& registry, const ShadowCascade& cascade, const Handle<Framebuffer> output) {
    const auto entity{registry.create()};
    registry.emplace<ShadowCascade>(entity, cascade);
    registry.emplace<RenderTarget>(entity, RenderTarget{.Output = output, .Viewpoint = entity, .Layers = RenderLayers::Of({RenderLayer::ShadowCasters})});
    // Where it is seen from is computed in every frame: see ShadowCascadeSystem.
    registry.emplace<ViewTransform>(entity);
    registry.emplace<Projection>(entity);
    return entity;
}

#pragma endregion
