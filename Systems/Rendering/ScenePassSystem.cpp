#include "ScenePassSystem.h"

#include "AssetStores/MaterialAsset.h"
#include "Components/RenderingComponents.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Rendering/MaterialTextures.h"
#include "Rendering/RenderPasses.h"
#include "Rendering/SceneTarget.h"
#include "Shaders/GlslShaders/Common/Bindings.h"

#include <array>

namespace {

// What is blended, over the rest that is drawn already: see "Transparency" in Docs/Rendering.md.
void DrawBlended(const RenderContext& context, SceneTarget& target, const GpuSampler sampler) {
    auto& commands{context.Device.GetCommands()};
    target.BindBlended();
    commands.Use(context.Pipelines.SceneBlended);
    context.Scene.DrawBatches(AlphaMode::Blend, [&](const MaterialAsset& material) { VE::MaterialTextures::BindAll(commands, material, context.Assets.Textures); });

    // Without the depths: the pipeline has none.
    const std::array result{&target.GetColor()};
    commands.SetRenderTarget(result, nullptr);
    commands.BindTexture(VE::Bindings::AccumulatedColorBinding, target.GetAccumulatedColor(), sampler);
    commands.BindTexture(VE::Bindings::AccumulatedWeightBinding, target.GetAccumulatedWeight(), sampler);
    commands.Use(context.Pipelines.CompositeBlended);
    commands.Draw(RenderPasses::FullScreenVertices);
    // The next view is drawn on them: they cannot be bound then.
    commands.UnbindTexture(VE::Bindings::AccumulatedColorBinding);
    commands.UnbindTexture(VE::Bindings::AccumulatedWeightBinding);
}

// Where the opaque surfaces have left nothing.
void DrawSky(const RenderContext& context) {
    auto& commands{context.Device.GetCommands()};
    commands.Use(context.Pipelines.Sky);
    commands.SetPushConstants(context.Sky.GetData());
    commands.Draw(RenderPasses::FullScreenVertices);
}

}

ScenePassSystem::ScenePassSystem(GpuDevice& device)
    : _layerSampler{device.GetSampler({.MinFilter = TextureFilter::Nearest, .MagFilter = TextureFilter::Nearest})}, _lights{device} {}

void ScenePassSystem::Update(const entt::registry& registry, RenderContext& context) {
    auto& commands{context.Device.GetCommands()};
    RenderPasses::ForEach(registry, context, RenderLayer::SceneMeshes, [&](const RenderPasses::DrawnView& drawn) {
        // What the prepass drew, and the blended surfaces, which it left.
        RenderPasses::BindCulled(context, drawn.View);
        auto& sceneTarget{context.Targets.Prepare(drawn.View.Output, drawn.Output)};
        sceneTarget.BindColor();
        context.Camera.Set(drawn.ViewTransform, drawn.ProjectionMatrix);
        _lights.Set(registry, context.Framebuffers, drawn.ViewTransform);
        context.Sky.BindIrradiance();

        const auto bindTextures{[&](const MaterialAsset& material) { VE::MaterialTextures::BindAll(commands, material, context.Assets.Textures); }};
        commands.Use(context.Pipelines.Scene);
        context.Scene.DrawBatches(AlphaMode::Opaque, bindTextures);
        commands.Use(context.Pipelines.SceneMasked);
        context.Scene.DrawBatches(AlphaMode::Mask, bindTextures);
        if (drawn.View.Layers.Contains(RenderLayer::Sky)) {
            DrawSky(context);
        }
        if (context.Scene.Has(AlphaMode::Blend)) {
            DrawBlended(context, sceneTarget, _layerSampler);
        }
    });
}
