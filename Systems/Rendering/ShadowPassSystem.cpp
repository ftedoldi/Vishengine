#include "ShadowPassSystem.h"

#include "AssetStores/MaterialAsset.h"
#include "Components/RenderingComponents.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "RenderingComponents/MaterialTextures.h"
#include "RenderingComponents/RenderPasses.h"

void ShadowPassSystem::Update(const entt::registry& registry, RenderContext& context) {
    RenderPasses::ForEach(registry, context, RenderLayer::ShadowCasters, [&](const RenderPasses::DrawnTarget& drawn) {
        auto& commands{context.Device.GetCommands()};
        drawn.Output.BindWithoutClearing();
        RenderPasses::CullAndBind(registry, context, drawn.Target, RenderLayer::ShadowCasters);
        context.Camera.Set(drawn.ViewTransform, drawn.ProjectionMatrix);

        // Nearly everything needs no material: it is drawn at once, but for the sides of the triangles that each material shows.
        commands.Use(context.Shaders.Shadow);
        context.Scene.DrawSolidWithoutMaterials();

        commands.Use(context.Shaders.ShadowHoles);
        context.Scene.DrawBatches(SurfaceKind::WithHoles, [&](const MaterialAsset& material) { VE::MaterialTextures::BindDiffuse(commands, material, context.Assets.Textures); });
    });
}
