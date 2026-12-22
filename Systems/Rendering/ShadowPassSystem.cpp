#include "ShadowPassSystem.h"

#include "Components/RenderingComponents.h"
#include "Coordinates/Transform.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "RenderingComponents/RenderPasses.h"

void ShadowPassSystem::Update(const entt::registry& registry, RenderContext& context) {
    RenderPasses::ForEach(registry, context, RenderLayer::ShadowCasters, [&](entt::entity, const RenderTarget& target, const Transform& viewTransform, const glm::mat4& projectionMatrix) {
        RenderPasses::CullAndBind(registry, context, target, RenderLayer::ShadowCasters);
        context.Device.GetCommands().Use(context.Shaders.Shadow);
        context.Camera.Set(viewTransform, projectionMatrix);

        // No material is needed: everything is drawn at once, but for the sides of the triangles that each material shows.
        context.Scene.DrawWithoutTextures();
    });
}
