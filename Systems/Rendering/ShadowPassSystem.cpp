#include "ShadowPassSystem.h"

#include "AssetStores/MaterialAsset.h"
#include "AssetStores/TextureStore.h"
#include "Components/RenderingComponents.h"
#include "Coordinates/Transform.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "RenderingComponents/RenderPasses.h"
#include "Shaders/GlslShaders/Common/Bindings.h"

void ShadowPassSystem::Update(const entt::registry& registry, RenderContext& context) {
    RenderPasses::ForEach(registry, context, RenderLayer::ShadowCasters, [&](entt::entity, const RenderTarget& target, const Transform& viewTransform, const glm::mat4& projectionMatrix) {
        auto& commands{context.Device.GetCommands()};
        RenderPasses::CullAndBind(registry, context, target, RenderLayer::ShadowCasters);
        context.Camera.Set(viewTransform, projectionMatrix);

        // Nearly everything needs no material: it is drawn at once, but for the sides of the triangles that each material shows.
        commands.Use(context.Shaders.Shadow);
        context.Scene.DrawSolidWithoutMaterials();

        commands.Use(context.Shaders.ShadowHoles);
        context.Scene.DrawBatches(SurfaceKind::WithHoles, [&](const MaterialAsset& material) {
            if (const auto* const textureDiffuse{context.Assets.Textures.Get(material.TextureDiffuse)}) {
                textureDiffuse->Bind(commands, VE::Bindings::TextureDiffuseBinding);
            }
        });
    });
}
