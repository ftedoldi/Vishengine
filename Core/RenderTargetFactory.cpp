#include "RenderTargetFactory.h"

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

entt::entity RenderTargetFactory::CreateShadowMap(entt::registry& registry, const entt::entity light, const Handle<Framebuffer> output) {
    const auto entity{registry.create()};
    registry.emplace<RenderTarget>(entity, RenderTarget{.Output = output, .Viewpoint = light, .Layers = RenderLayers::Of({RenderLayer::ShadowCasters})});
    return entity;
}

#pragma endregion
