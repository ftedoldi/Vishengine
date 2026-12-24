#pragma once

#include "Platform/Gpu/Framebuffer.h"

#include <glm/vec2.hpp>

#include <cstddef>

/**
 * \brief What the framebuffer of a view has: the scene is drawn as light, and the light becomes the image that is shown.
 *  What helps to debug is drawn over that one.
 */
namespace VE::ViewImages {

/**
 * \brief The place, among the images of colors, of the image that is shown.
 */
constexpr std::size_t Shown{0};

/**
 * \brief The place, among the images of colors, of the light of the scene.
 */
constexpr std::size_t Light{1};

/**
 * \brief The place, among the images of colors, of the light of the blended surfaces, added up. Its alpha is how much of
 *  what is behind them is seen. Only for who draws the scene.
 */
constexpr std::size_t BlendedLight{2};

/**
 * \brief The place, among the images of colors, of what that light is to be divided by.
 */
constexpr std::size_t BlendedWeight{3};

/**
 * \brief Tells whether a framebuffer is the one of a view, and not of a shadow map.
 * \param framebuffer The framebuffer to ask about.
 * \return Whether it has the images of a view.
 */
[[nodiscard]] bool AreIn(const Framebuffer& framebuffer);

/**
 * \brief Describes the framebuffer of a view.
 * \param size The width and the height, in texels.
 * \return The description. What it is cleared to is the light of the background.
 */
[[nodiscard]] FramebufferSpec MakeSpec(glm::ivec2 size);

}
