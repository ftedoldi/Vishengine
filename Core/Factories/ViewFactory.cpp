#include "ViewFactory.h"

#include "Components/Projections.h"
#include "Components/Transforms/ViewTransform.h"

#pragma region Views

entt::entity ViewFactory::CreateView(entt::registry& registry, const entt::entity viewpoint, const Handle<Framebuffer> output,
                                     const std::initializer_list<RenderLayer> otherLayers) {
    auto layers{RenderLayers::Of(otherLayers)};
    layers.Add(RenderLayer::SceneMeshes);
    layers.Add(RenderLayer::Sky);

    const auto entity{registry.create()};
    registry.emplace<View>(entity, View{.Output = output, .Viewpoint = viewpoint, .Layers = layers});
    return entity;
}

entt::entity ViewFactory::CreateShadowMap(entt::registry& registry, const ShadowCascade& cascade, const Handle<Framebuffer> output) {
    const auto entity{registry.create()};
    registry.emplace<ShadowCascade>(entity, cascade);
    registry.emplace<View>(entity, View{.Output = output, .Viewpoint = entity, .Layers = RenderLayers::Of({RenderLayer::ShadowCasters})});
    // Where it is seen from is computed in every frame: see ShadowCascadeSystem.
    registry.emplace<ViewTransform>(entity);
    registry.emplace<Projection>(entity);
    return entity;
}

#pragma endregion
