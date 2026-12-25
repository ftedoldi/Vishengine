#include "SceneTarget.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Rendering/RenderFormats.h"
#include "Shaders/GlslShaders/Common/SceneConstants.h"

#include <array>
#include <cstddef>

namespace {

// The images of the blended surfaces.
constexpr std::size_t AccumulatedColor{0};
constexpr std::size_t AccumulatedWeight{1};

FramebufferSpec LitSpec(const glm::ivec2 size, const glm::vec4 background) {
    return {.Width = size.x,
            .Height = size.y,
            .ColorFormats = {VE::RenderFormats::HdrColor},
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
    : _device{device}, _lit{device, LitSpec(size, background)}, _blended{device, BlendedSpec()} {}

void SceneTarget::Resize(const glm::ivec2 size) {
    _lit.Resize(size.x, size.y);
}

void SceneTarget::Bind() const {
    _lit.Bind();
}

void SceneTarget::BindBlended() {
    _blended.Resize(_lit.GetSize().x, _lit.GetSize().y);
    auto& commands{_device.GetCommands()};
    const std::array colors{&GetAccumulatedColor(), &GetAccumulatedWeight()};
    commands.SetRenderTarget(colors, &GetDepth());
    commands.ClearRenderTarget({.Color = _blended.GetClearColor()});
}

#pragma region Getters

const GpuImage& SceneTarget::GetColor() const {
    return _lit.GetColorImage();
}

const GpuImage& SceneTarget::GetDepth() const {
    return _lit.GetDepthImage();
}

const GpuImage& SceneTarget::GetAccumulatedColor() const {
    return _blended.GetColorImage(AccumulatedColor);
}

const GpuImage& SceneTarget::GetAccumulatedWeight() const {
    return _blended.GetColorImage(AccumulatedWeight);
}

#pragma endregion
