#include "RenderTargetFactory.h"

namespace {

entt::entity CreateTarget(entt::registry& registry, const entt::entity viewpoint, const FramebufferID framebuffer, const ShaderID shader,
                          const std::initializer_list<RenderLayer> layers) {
    RenderPass pass{.ShaderHandle = shader};
    for (const auto layer : layers) {
        pass.LayersMask.Layers.set(static_cast<std::size_t>(layer));
    }

    const auto entity{registry.create()};
    auto& target{registry.emplace<RenderTarget>(entity)};
    target.Viewpoint = viewpoint;
    target.FramebufferHandle = framebuffer;
    target.Passes.push_back(pass);
    return entity;
}

}

entt::entity RenderTargetFactory::CreateMain(entt::registry& registry, const entt::entity viewpoint, const std::initializer_list<RenderLayer> otherLayers) {
    const auto target{CreateTarget(registry, viewpoint, FramebufferID::Main, ShaderID::Standard, {RenderLayer::SceneMeshes})};
    auto& layers{registry.get<RenderTarget>(target).Passes.front().LayersMask.Layers};
    for (const auto layer : otherLayers) {
        layers.set(static_cast<std::size_t>(layer));
    }
    registry.emplace<LitPassTag>(target);
    return target;
}

entt::entity RenderTargetFactory::CreateShadowMap(entt::registry& registry, const entt::entity light) {
    return CreateTarget(registry, light, FramebufferID::Shadow, ShaderID::Shadow, {RenderLayer::ShadowCasters});
}
