#include "ViewImages.h"

#include "RenderingComponents/RenderFormats.h"

namespace {

// A dark gray: 10% of the way to white, as it is shown.
constexpr float BackgroundLight{0.01f};

}

bool VE::ViewImages::AreIn(const Framebuffer& framebuffer) {
    return framebuffer.GetColorImageCount() > BlendedWeight;
}

FramebufferSpec VE::ViewImages::MakeSpec(const glm::ivec2 size) {
    // In the order of their places.
    return {.Width = size.x,
            .Height = size.y,
            .ColorFormats = {RenderFormats::Color, RenderFormats::Light, RenderFormats::Light, RenderFormats::Weight},
            .DepthFormat = RenderFormats::Depth,
            .ClearColor = {BackgroundLight, BackgroundLight, BackgroundLight, 1.f}};
}
