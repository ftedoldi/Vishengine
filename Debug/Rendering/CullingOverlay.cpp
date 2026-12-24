#include "CullingOverlay.h"

#include "AssetStores/MaterialAsset.h"
#include "Platform/Gpu/GpuCommands.h"
#include "RenderingComponents/RenderFormats.h"
#include "RenderingComponents/RenderPasses.h"
#include "Shaders/GlslShaders/Common/Bindings.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace {

// Pixels from a tap of the blur to the next: the halo reaches about four times as far.
constexpr float HaloSpreadPixels{2.f};

constexpr float FillOpacity{0.45f};
constexpr float HaloOpacity{0.85f};

// The blocks PushConstants of CullingMaskFragment.glsl, GaussianBlurFragment.glsl and CullingOverlayFragment.glsl (std140).
struct MaskConstants {
    glm::vec3 Color{};
};

struct BlurConstants {
    glm::vec2 Step{};
};

struct OverlayConstants {
    float FillOpacity{};
    float HaloOpacity{};
};

static_assert(offsetof(OverlayConstants, FillOpacity) == 0 && offsetof(OverlayConstants, HaloOpacity) == 4);

// Transparent black where nothing is drawn. The size comes with the first mask.
FramebufferSpec EmptySpec() {
    return {.Width = 1, .Height = 1, .ColorFormats = {VE::RenderFormats::Color}, .ClearColor = glm::vec4{0.f}};
}

FramebufferSpec MaskSpec() {
    FramebufferSpec spec{EmptySpec()};
    spec.DepthFormat = VE::RenderFormats::Depth;
    return spec;
}

}

CullingOverlay::CullingOverlay(GpuDevice& device, const RenderShaders& shaders)
    : _device{device}, _shaders{shaders}, _sampler{device.GetSampler({})}, _mask{device, MaskSpec()}, _blurredAlongX{device, EmptySpec()}, _halo{device, EmptySpec()} {}

#pragma region Drawing

void CullingOverlay::BeginMask(const glm::ivec2 size) {
    _mask.Resize(size.x, size.y);
    _blurredAlongX.Resize(size.x, size.y);
    _halo.Resize(size.x, size.y);
    _mask.Bind();
}

void CullingOverlay::AddToMask(const RenderContext& context, const glm::vec3 color) const {
    auto& commands{_device.GetCommands()};
    _mask.BindWithoutClearing();
    commands.Use(_shaders.CullingMask);
    commands.SetPushConstants(MaskConstants{.Color = color});
    context.Scene.DrawBatches([&](const MaterialAsset& material) {
        if (const auto* const textureDiffuse{context.Assets.Textures.Get(material.TextureDiffuse)}) {
            textureDiffuse->Bind(commands, VE::Bindings::TextureDiffuseBinding);
        }
    });
}

void CullingOverlay::Draw(const Framebuffer& target) const {
    _blur(_mask, _blurredAlongX, {HaloSpreadPixels, 0.f});
    _blur(_blurredAlongX, _halo, {0.f, HaloSpreadPixels});

    auto& commands{_device.GetCommands()};
    // Without the depths of the target: the pipeline has none.
    const std::array colors{&target.GetColorImage()};
    commands.SetRenderTarget(colors, nullptr);
    commands.BindTexture(VE::Bindings::CullingMaskBinding, _mask.GetColorImage(), _sampler);
    commands.BindTexture(VE::Bindings::CullingHaloBinding, _halo.GetColorImage(), _sampler);
    commands.Use(_shaders.CullingOverlay);
    commands.SetPushConstants(OverlayConstants{.FillOpacity = FillOpacity, .HaloOpacity = HaloOpacity});
    commands.Draw(RenderPasses::FullScreenVertices);
    // The next mask is drawn on them: they cannot be bound then.
    commands.UnbindTexture(VE::Bindings::CullingMaskBinding);
    commands.UnbindTexture(VE::Bindings::CullingHaloBinding);
}

#pragma endregion

void CullingOverlay::_blur(const Framebuffer& source, const Framebuffer& target, const glm::vec2 step) const {
    auto& commands{_device.GetCommands()};
    target.Bind();
    commands.BindTexture(VE::Bindings::BlurImageBinding, source.GetColorImage(), _sampler);
    commands.Use(_shaders.GaussianBlur);
    commands.SetPushConstants(BlurConstants{.Step = step});
    commands.Draw(RenderPasses::FullScreenVertices);
}
