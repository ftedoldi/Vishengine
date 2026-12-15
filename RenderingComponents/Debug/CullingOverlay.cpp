#include "CullingOverlay.h"

#include "Platform/Paths.h"

#include <glad/gl.h>

#include <cassert>

namespace {

// The units of the samplers of CullingMaskFragment.glsl, GaussianBlurFragment.glsl and CullingOverlayFragment.glsl.
constexpr GLuint DiffuseTextureUnit{0};
constexpr GLuint ImageTextureUnit{0};
constexpr GLuint MaskTextureUnit{0};
constexpr GLuint HaloTextureUnit{1};

// Pixels from a tap of the blur to the next: the halo reaches about four times as far.
constexpr float HaloSpreadPixels{2.f};

constexpr float FillOpacity{0.45f};
constexpr float HaloOpacity{0.85f};

constexpr GLsizei FullScreenTriangleVertices{3};

// A color that is empty (transparent black) when cleared, and the depth only where meshes are drawn.
FramebufferSpec MakeSpec(const bool hasDepth) {
    FramebufferSpec spec{.Width = 1, .Height = 1, .ColorAttachments = {AttachmentSpec{}}, .ClearColor = {0.f, 0.f, 0.f, 0.f}};
    if (hasDepth) {
        spec.DepthAttachment = AttachmentSpec{.Format = AttachmentFormat::Depth24Stencil8, .Storage = AttachmentStorage::Renderbuffer};
    }
    return spec;
}

}

CullingOverlay::CullingOverlay()
    : _maskShader{Paths::GetShadersDirectory() / "Scene/PickingVertex.glsl", Paths::GetShadersDirectory() / "Debug/CullingMaskFragment.glsl"},
      _blurShader{Paths::GetShadersDirectory() / "Screen/FullScreenVertex.glsl", Paths::GetShadersDirectory() / "Screen/GaussianBlurFragment.glsl"},
      _overlayShader{Paths::GetShadersDirectory() / "Screen/FullScreenVertex.glsl", Paths::GetShadersDirectory() / "Debug/CullingOverlayFragment.glsl"},
      _mask{MakeSpec(true)},
      _blurredAlongX{MakeSpec(false)},
      _halo{MakeSpec(false)} {
    glCreateVertexArrays(1, &_emptyVertexArray);
}

CullingOverlay::~CullingOverlay() {
    glDeleteVertexArrays(1, &_emptyVertexArray);
}

#pragma region Drawing

void CullingOverlay::BeginMask(const glm::ivec2 size) {
    _mask.Resize(size.x, size.y);
    _blurredAlongX.Resize(size.x, size.y);
    _halo.Resize(size.x, size.y);
    _mask.Bind();
}

void CullingOverlay::AddToMask(const RenderContext& context, const glm::vec3 color) const {
    _mask.BindWithoutClearing();
    glDepthFunc(GL_LEQUAL);
    _maskShader.UseProgram();
    _maskShader.SetUniformVec3("Color", color);
    for (const auto& batch : context.Scene.GetBatches()) {
        // Not null: GpuScene makes no batch for a material that has been released.
        const auto* const material{context.Assets.Materials.Get(batch.Material)};
        assert(material);
        if (const auto* const textureDiffuse{context.Assets.Textures.Get(material->TextureDiffuse)}) {
            textureDiffuse->BindTexture(DiffuseTextureUnit);
        }
        GpuScene::DrawCommands(batch.FirstCommand, batch.CommandCount, material->IsTwoSided);
    }
    glDepthFunc(GL_LESS);
}

void CullingOverlay::Draw(const Framebuffer& target) const {
    glBindVertexArray(_emptyVertexArray);

    _blurShader.UseProgram();
    _blurredAlongX.BindWithoutClearing();
    glDisable(GL_DEPTH_TEST);
    glBindTextureUnit(ImageTextureUnit, _mask.GetColorAttachmentID());
    _blurShader.SetUniformVec2("Step", {HaloSpreadPixels, 0.f});
    glDrawArrays(GL_TRIANGLES, 0, FullScreenTriangleVertices);

    _halo.BindWithoutClearing();
    glDisable(GL_DEPTH_TEST);
    glBindTextureUnit(ImageTextureUnit, _blurredAlongX.GetColorAttachmentID());
    _blurShader.SetUniformVec2("Step", {0.f, HaloSpreadPixels});
    glDrawArrays(GL_TRIANGLES, 0, FullScreenTriangleVertices);

    target.BindWithoutClearing();
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    _overlayShader.UseProgram();
    _overlayShader.SetUniformFloat("FillOpacity", FillOpacity);
    _overlayShader.SetUniformFloat("HaloOpacity", HaloOpacity);
    glBindTextureUnit(MaskTextureUnit, _mask.GetColorAttachmentID());
    glBindTextureUnit(HaloTextureUnit, _halo.GetColorAttachmentID());
    glDrawArrays(GL_TRIANGLES, 0, FullScreenTriangleVertices);

    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glBindVertexArray(0);
}

#pragma endregion
