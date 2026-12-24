#include "ScenePassSystem.h"

#include "AssetStores/MaterialAsset.h"
#include "AssetStores/TextureStore.h"
#include "Components/RenderingComponents.h"
#include "Platform/Gpu/GpuCommands.h"
#include "RenderingComponents/RenderPasses.h"
#include "RenderingComponents/SceneTarget.h"
#include "Shaders/GlslShaders/Common/Bindings.h"

#include <array>

namespace {

void BindTextures(GpuCommands& commands, const MaterialAsset& material, const TextureStore& textures) {
    if (const auto* const textureDiffuse{textures.Get(material.TextureDiffuse)}) {
        textureDiffuse->Bind(commands, VE::Bindings::TextureDiffuseBinding);
    }
    if (const auto* const textureSpecular{textures.Get(material.TextureSpecular)}) {
        textureSpecular->Bind(commands, VE::Bindings::TextureSpecularBinding);
    }
}

// What is blended, over the rest that is drawn already: see "Transparency" in Docs/Rendering.md.
void DrawBlended(const RenderContext& context, SceneTarget& target, const GpuSampler sampler) {
    auto& commands{context.Device.GetCommands()};
    target.BindBlended();
    commands.Use(context.Shaders.SceneBlended);
    context.Scene.DrawBatches(SurfaceKind::Blended, [&](const MaterialAsset& material) { BindTextures(commands, material, context.Assets.Textures); });

    // Without the depths: the pipeline has none.
    const std::array result{&target.GetLight()};
    commands.SetRenderTarget(result, nullptr);
    commands.BindTexture(VE::Bindings::BlendedLightBinding, target.GetBlendedLight(), sampler);
    commands.BindTexture(VE::Bindings::BlendedWeightBinding, target.GetBlendedWeight(), sampler);
    commands.Use(context.Shaders.BlendedLayers);
    commands.Draw(RenderPasses::FullScreenVertices);
    // The next view is drawn on them: they cannot be bound then.
    commands.UnbindTexture(VE::Bindings::BlendedLightBinding);
    commands.UnbindTexture(VE::Bindings::BlendedWeightBinding);
}

}

ScenePassSystem::ScenePassSystem(GpuDevice& device)
    : _layerSampler{device.GetSampler({.MinFilter = TextureFilter::Nearest, .MagFilter = TextureFilter::Nearest})}, _lights{device} {}

void ScenePassSystem::Update(const entt::registry& registry, RenderContext& context) {
    auto& commands{context.Device.GetCommands()};
    RenderPasses::ForEach(registry, context, RenderLayer::SceneMeshes, [&](const RenderPasses::DrawnTarget& drawn) {
        RenderPasses::CullAndBind(registry, context, drawn.Target, RenderLayer::SceneMeshes);
        auto& sceneTarget{context.Targets.Prepare(drawn.Target.Output, drawn.Output)};
        sceneTarget.Bind();
        context.Camera.Set(drawn.ViewTransform, drawn.ProjectionMatrix);
        _lights.Set(registry, context.Framebuffers, drawn.ViewTransform);

        const auto bindTextures{[&](const MaterialAsset& material) { BindTextures(commands, material, context.Assets.Textures); }};
        commands.Use(context.Shaders.Scene);
        context.Scene.DrawBatches(SurfaceKind::Solid, bindTextures);
        commands.Use(context.Shaders.SceneHoles);
        context.Scene.DrawBatches(SurfaceKind::WithHoles, bindTextures);
        if (context.Scene.Has(SurfaceKind::Blended)) {
            DrawBlended(context, sceneTarget, _layerSampler);
        }
    });
}
