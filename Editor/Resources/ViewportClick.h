#pragma once

#include "Core/Raycaster.h"

#include <optional>

// The click in the viewport of this frame. Written by PickRequestSystem at every update.
struct ViewportClick {
    // From the camera, through the clicked pixel, up to the far plane: nothing in a frame without a click.
    std::optional<Ray> PickingRay{};
};
