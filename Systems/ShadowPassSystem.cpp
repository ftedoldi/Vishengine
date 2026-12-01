#include "ShadowPassSystem.h"

#include "Platform/Framebuffer.h"
#include "RenderingComponents/RenderPasses.h"
#include "Shaders/Shader.h"

#include <glad/gl.h>

void ShadowPassSystem::Update(entt::registry& registry, RenderContext& context) {
    RenderPasses::ForEach(registry, context, RenderLayer::ShadowCasters, [&](entt::entity, const RenderTarget& target, const RenderPass& pass, const Transform& viewTransform, const glm::mat4& projectionMatrix) {
        RenderPasses::CullAndBind(registry, context, target);
        const auto* const shader{context.Shaders.GetShader(pass.ShaderHandle)};
        shader->UseProgram();
        shader->SetUniformMat4("Projection", projectionMatrix);
        shader->SetUniformMat4("View", viewTransform.ToMatrix());

        // No material is needed: everything is drawn at once.
        GpuScene::DrawCommands(0, context.Scene.GetCommandCount());
        glBindVertexArray(0);
    });
}
