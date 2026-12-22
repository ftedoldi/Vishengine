#pragma once

#include "Core/Raycaster.h"

#include <optional>

/**
 * \brief The click in the viewport of this frame.
 */
struct ViewportClick {
    /**
     * \brief From the camera, through the clicked pixel, up to the far plane. Empty in a frame without a click.
     */
    std::optional<Ray> PickingRay{};
};
