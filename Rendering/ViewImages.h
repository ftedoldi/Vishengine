#pragma once

#include "Platform/Gpu/Framebuffer.h"

#include <glm/vec2.hpp>

/**
 * \brief The framebuffer that a view is shown in: the image, and the depths of what is in it, for what is drawn over it to
 *  help to debug. The scene is drawn on a SceneTarget first.
 */
namespace VE::ViewImages {

/**
 * \brief Describes the framebuffer of a view.
 * \param size The width and the height, in texels.
 * \return The description. What it is cleared to is the light of the background.
 */
[[nodiscard]] FramebufferSpec MakeSpec(glm::ivec2 size);

}
