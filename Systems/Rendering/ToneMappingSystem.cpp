#include "ToneMappingSystem.h"

#include "Components/RenderingComponents.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "RenderingComponents/RenderPasses.h"
#include "RenderingComponents/ViewImages.h"
#include "Resources/ImageSettings.h"
#include "Shaders/GlslShaders/Common/Bindings.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace {

constexpr uint32_t FullScreenTriangleVertices{3};

// The block PushConstants of ToneMappingFragment.glsl (std140).
struct ToneMappingConstants {
    float Exposure{};
    uint32_t RollsOff{};
};

static_assert(offsetof(ToneMappingConstants, Exposure) == 0 && offsetof(ToneMappingConstants, RollsOff) == 4);

ToneMappingConstants MakeConstants(const ImageSettings& settings) {
    return {.Exposure = std::exp2(settings.Exposure), .RollsOff = settings.Curve == ToneMapping::Neutral ? 1u : 0u};
}

}

ToneMappingSystem::ToneMappingSystem(GpuDevice& device)
    : _sampler{device.GetSampler({.MinFilter = TextureFilter::Nearest, .MagFilter = TextureFilter::Nearest})} {}

void ToneMappingSystem::Update(const entt::registry& registry, const RenderContext& context) const {
    const auto* const settings{registry.ctx().find<const ImageSettings>()};
    const auto constants{MakeConstants(settings ? *settings : ImageSettings{})};

    auto& commands{context.Device.GetCommands()};
    registry.view<const RenderTarget>().each([&](const RenderTarget& target) {
        const auto* const framebuffer{context.Framebuffers.Get(target.Output)};
        if (!framebuffer || !VE::ViewImages::AreIn(*framebuffer) || !RenderPasses::IsViewpoint(registry, target.Viewpoint)) {
            return;
        }
        // Without the depths: the pipeline has none.
        const std::array shown{&framebuffer->GetColorImage(VE::ViewImages::Shown)};
        commands.SetRenderTarget(shown, nullptr);
        commands.BindTexture(VE::Bindings::ViewLightBinding, framebuffer->GetColorImage(VE::ViewImages::Light), _sampler);
        commands.Use(context.Shaders.ToneMapping);
        commands.SetPushConstants(constants);
        commands.Draw(FullScreenTriangleVertices);
    });
    // The next frame draws on the light: it cannot be bound then.
    commands.UnbindTexture(VE::Bindings::ViewLightBinding);
}
