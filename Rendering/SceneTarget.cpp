#include "SceneTarget.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Rendering/RenderFormats.h"
#include "Shaders/GlslShaders/Common/DepthRange.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"

#include <array>
#include <cstddef>

namespace {

// The images of the opaque surfaces.
constexpr std::size_t Color{0};
constexpr std::size_t Normal{1};

// The images of the blended ones.
constexpr std::size_t AccumulatedColor{0};
constexpr std::size_t AccumulatedWeight{1};

FramebufferSpec OpaqueSpec(const glm::ivec2 size, const glm::vec4 background) {
    return {.Width = size.x,
            .Height = size.y,
            .ColorFormats = {VE::RenderFormats::HdrColor, VE::RenderFormats::Normal},
            .DepthFormat = VE::RenderFormats::Depth,
            .ClearColor = background,
            .Samples = VE::Scene::SampleCount};
}

FramebufferSpec BlendedSpec() {
    // With no surface nothing is added, and all of what is behind is seen.
    return {.Width = 1,
            .Height = 1,
            .ColorFormats = {VE::RenderFormats::HdrColor, VE::RenderFormats::Weight},
            .ClearColor = {0.f, 0.f, 0.f, 1.f},
            .Samples = VE::Scene::SampleCount};
}

}

SceneTarget::SceneTarget(GpuDevice& device, const glm::ivec2 size, const glm::vec4 background)
    : _device{device}, _opaque{device, OpaqueSpec(size, background)}, _blended{device, BlendedSpec()} {}

void SceneTarget::Resize(const glm::ivec2 size) {
    _opaque.Resize(size.x, size.y);
}

void SceneTarget::BindPrepass() const {
    auto& commands{_device.GetCommands()};
    const std::array normals{&GetNormal()};
    commands.SetRenderTarget(normals, &GetDepth());
    commands.ClearRenderTarget({.Color = glm::vec4{0.f}, .Depth = VE::DepthRange::FarthestDepth});
}

void SceneTarget::BindColor() const {
    auto& commands{_device.GetCommands()};
    const std::array colors{&GetColor()};
    commands.SetRenderTarget(colors, &GetDepth());
    commands.ClearRenderTarget({.Color = _opaque.GetClearColor()});
}

void SceneTarget::BindBlended() {
    _blended.Resize(_opaque.GetSize().x, _opaque.GetSize().y);
    auto& commands{_device.GetCommands()};
    const std::array colors{&GetAccumulatedColor(), &GetAccumulatedWeight()};
    commands.SetRenderTarget(colors, &GetDepth());
    commands.ClearRenderTarget({.Color = _blended.GetClearColor()});
}

#pragma region Getters

const GpuImage& SceneTarget::GetColor() const {
    return _opaque.GetColorImage(Color);
}

const GpuImage& SceneTarget::GetDepth() const {
    return _opaque.GetDepthImage();
}

const GpuImage& SceneTarget::GetNormal() const {
    return _opaque.GetColorImage(Normal);
}

const GpuImage& SceneTarget::GetAccumulatedColor() const {
    return _blended.GetColorImage(AccumulatedColor);
}

const GpuImage& SceneTarget::GetAccumulatedWeight() const {
    return _blended.GetColorImage(AccumulatedWeight);
}

#pragma endregion
