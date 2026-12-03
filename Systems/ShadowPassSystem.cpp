#include "ShadowPassSystem.h"

#include "Platform/Framebuffer.h"
#include "RenderingComponents/RenderPasses.h"
#include "Shaders/Shader.h"

#include <glad/gl.h>

void ShadowPassSystem::Update(const entt::registry& registry, RenderContext& context) {
    RenderPasses::ForEach(registry, context, RenderLayer::ShadowCasters, [&](entt::entity, const RenderTarget& target, const Transform& viewTransform, const glm::mat4& projectionMatrix) {
        RenderPasses::CullAndBind(registry, context, target);
        const auto& shader{context.Shaders.Shadow};
        shader.UseProgram();
        shader.SetUniformMat4("Projection", projectionMatrix);
        shader.SetUniformMat4("View", viewTransform.ToMatrix());

        // No material is needed: everything is drawn at once, but for the sides of the triangles that each material shows.
        context.Scene.DrawAllCommands();
        glBindVertexArray(0);
    });
}
