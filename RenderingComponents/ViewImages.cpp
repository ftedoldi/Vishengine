#include "ViewImages.h"

#include "RenderingComponents/RenderFormats.h"

namespace {

// A dark gray: 10% of the way to white, as it is shown.
constexpr float BackgroundLight{0.01f};

}

FramebufferSpec VE::ViewImages::MakeSpec(const glm::ivec2 size) {
    return {.Width = size.x,
            .Height = size.y,
            .ColorFormats = {RenderFormats::Color},
            .DepthFormat = RenderFormats::Depth,
            .ClearColor = {BackgroundLight, BackgroundLight, BackgroundLight, 1.f}};
}
