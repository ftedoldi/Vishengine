#include "MeshPicker.h"

#include "DataStructures/Frustum.h"

#include <glad/gl.h>
#include <glm/gtc/matrix_transform.hpp>

#include <array>
#include <cassert>

namespace {

constexpr int DiffuseTextureUnit{0};

}

MeshPicker::MeshPicker() {
    glCreateTextures(GL_TEXTURE_2D, 1, &_identifierTexture);
    glTextureStorage2D(_identifierTexture, 1, GL_R32UI, 1, 1);
    glCreateTextures(GL_TEXTURE_2D, 1, &_depthTexture);
    glTextureStorage2D(_depthTexture, 1, GL_DEPTH_COMPONENT32F, 1, 1);
    glCreateFramebuffers(1, &_framebuffer);
    glNamedFramebufferTexture(_framebuffer, GL_COLOR_ATTACHMENT0, _identifierTexture, 0);
    glNamedFramebufferTexture(_framebuffer, GL_DEPTH_ATTACHMENT, _depthTexture, 0);
}

MeshPicker::~MeshPicker() {
    glDeleteFramebuffers(1, &_framebuffer);
    glDeleteTextures(1, &_identifierTexture);
    glDeleteTextures(1, &_depthTexture);
}

std::optional<RaycastHit> MeshPicker::Pick(GpuScene& gpuScene,
                                           const std::size_t view,
                                           const AssetLibrary& assets,
                                           const Shader& cullingShader,
                                           const Shader& pickingShader,
                                           const PickRequest& request) const {
    const auto& [viewTransform, projectionMatrix, position, viewportSize]{request};

    // Moves the pixel to the center of the view, and scales it up to the whole view.
    const auto pixelMatrix{glm::scale(glm::mat4{1.f}, glm::vec3{viewportSize, 1.f}) * glm::translate(glm::mat4{1.f}, glm::vec3{-position, 0.f})};
    const auto pixelProjectionMatrix{pixelMatrix * projectionMatrix};
    const auto viewMatrix{viewTransform.ToMatrix()};

    gpuScene.Cull(view, FrustumUtils::FromMatrix(pixelProjectionMatrix * viewMatrix), cullingShader);

    // 0 means nothing.
    constexpr std::array<GLuint, 4> noIdentifier{};
    constexpr float farDepth{1.f};
    glClearNamedFramebufferuiv(_framebuffer, GL_COLOR, 0, noIdentifier.data());
    glClearNamedFramebufferfv(_framebuffer, GL_DEPTH, 0, &farDepth);
    glBindFramebuffer(GL_FRAMEBUFFER, _framebuffer);
    glViewport(0, 0, 1, 1);
    glEnable(GL_DEPTH_TEST);

    pickingShader.UseProgram();
    pickingShader.SetUniformMat4("Projection", pixelProjectionMatrix);
    pickingShader.SetUniformMat4("View", viewMatrix);
    pickingShader.SetUniformInt("TextureDiffuse0", DiffuseTextureUnit);
    gpuScene.BindForDrawing(view);
    for (const auto& batch : gpuScene.GetBatches()) {
        // Not null: GpuScene makes no batch for a material that has been released.
        const auto* const material{assets.Materials.Get(batch.Material)};
        assert(material);
        pickingShader.SetUniformVec4("DiffuseColor", material->ColorDiffuse);
        const auto* const textureDiffuse{assets.Textures.Get(material->TextureDiffuse)};
        pickingShader.SetBool("HasTextureDiffuse", textureDiffuse != nullptr);
        if (textureDiffuse) {
            textureDiffuse->BindTexture(DiffuseTextureUnit);
        }
        GpuScene::DrawCommands(batch.FirstCommand, batch.CommandCount, material->IsTwoSided);
    }
    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    GLuint identifier{};
    glGetTextureImage(_identifierTexture, 0, GL_RED_INTEGER, GL_UNSIGNED_INT, sizeof(identifier), &identifier);
    if (identifier == 0) {
        return std::nullopt;
    }

    float depth{};
    glGetTextureImage(_depthTexture, 0, GL_DEPTH_COMPONENT, GL_FLOAT, sizeof(depth), &depth);
    const auto viewPosition{glm::inverse(projectionMatrix) * glm::vec4{position, depth * 2.f - 1.f, 1.f}};
    const glm::vec3 point{viewTransform.Invert().TransformPosition(glm::vec3{viewPosition} / viewPosition.w)};
    return RaycastHit{gpuScene.GetInstanceEntity(identifier - 1), glm::length(glm::vec3{viewPosition} / viewPosition.w), point};
}
