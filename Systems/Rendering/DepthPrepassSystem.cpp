#include "DepthPrepassSystem.h"

#include "AssetStores/MaterialAsset.h"
#include "Components/RenderingComponents.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Rendering/MaterialTextures.h"
#include "Rendering/RenderPasses.h"

void DepthPrepassSystem::Update(const entt::registry& registry, RenderContext& context) {
    RenderPasses::ForEach(registry, context, RenderLayer::SceneMeshes, [&](const RenderPasses::DrawnView& drawn) {
        auto& commands{context.Device.GetCommands()};
        const auto& target{context.Targets.Prepare(drawn.View.Output, drawn.Output)};
        target.BindPrepass();
        context.Camera.Set(drawn.ViewTransform, drawn.ProjectionMatrix);

        RenderPasses::DrawVisibleDepths(registry, context, drawn.View, RenderLayer::SceneMeshes, target.GetDepth(), [&] {
            commands.Use(context.Pipelines.DepthPrepass);
            context.Scene.DrawOpaqueWithoutMaterials();
            commands.Use(context.Pipelines.DepthPrepassMasked);
            context.Scene.DrawBatches(AlphaMode::Mask, [&](const MaterialAsset& material) { VE::MaterialTextures::BindDiffuse(commands, material, context.Assets.Textures); });
        });
    });
}
