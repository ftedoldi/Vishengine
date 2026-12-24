#include "ToneMappingSystem.h"

#include "Components/RenderingComponents.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "RenderingComponents/RenderPasses.h"
#include "Resources/ImageSettings.h"
#include "Shaders/GlslShaders/Common/Bindings.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace {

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
        const auto* const scene{context.Targets.Find(target.Output)};
        if (!framebuffer || !scene || !target.Layers.Contains(RenderLayer::SceneMeshes) || !RenderPasses::IsViewpoint(registry, target.Viewpoint)) {
            return;
        }
        // Without the depths: the pipeline has none.
        const std::array shown{&framebuffer->GetColorImage()};
        commands.SetRenderTarget(shown, nullptr);
        commands.BindTexture(VE::Bindings::ViewLightBinding, scene->GetLight(), _sampler);
        commands.Use(context.Shaders.ToneMapping);
        commands.SetPushConstants(constants);
        commands.Draw(RenderPasses::FullScreenVertices);

        // Only the depths, which were cleared to the farthest.
        commands.SetRenderTarget({}, &framebuffer->GetDepthImage());
        commands.BindTexture(VE::Bindings::ViewDepthBinding, scene->GetDepth(), _sampler);
        commands.Use(context.Shaders.ViewDepth);
        commands.Draw(RenderPasses::FullScreenVertices);
    });
    // The next frame draws on them: they cannot be bound then.
    commands.UnbindTexture(VE::Bindings::ViewLightBinding);
}
