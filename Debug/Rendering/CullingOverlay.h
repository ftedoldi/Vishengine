#pragma once

#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuSampler.h"
#include "RenderingComponents/RenderContext.h"
#include "RenderingComponents/RenderShaders.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

/**
 * \brief Colors the meshes of a view over the image already drawn: see-through on them, with a soft halo around. In
 *  each frame: BeginMask(), AddToMask() for each color, Draw(). See Docs/FrustumCullingView.md.
 */
class CullingOverlay {
public:
    /**
     * \brief Makes the overlay.
     * \param device The GPU device. It outlives the overlay.
     * \param shaders The pipelines to draw with. They outlive the overlay.
     */
    CullingOverlay(GpuDevice& device, const RenderShaders& shaders);

#pragma region Drawing

    /**
     * \brief Starts a mask with nothing in it.
     * \param size The width and the height of the image that Draw() will draw on, in texels.
     */
    void BeginMask(glm::ivec2 size);

    /**
     * \brief Adds the view of the scene that is bound to the mask, as the camera of the context sees it. A mesh covers
     *  the ones behind it. At the same depth, the one that was added first stays.
     * \param context What the rendering systems share. A view of its scene is bound: see GpuScene::BindForDrawing().
     * \param color The color of these meshes, from 0 to 1.
     */
    void AddToMask(const RenderContext& context, glm::vec3 color) const;

    /**
     * \brief Draws the mask over the first image of colors of a framebuffer. The next draws go on that image.
     * \param target The framebuffer, as large as BeginMask() was told.
     */
    void Draw(const Framebuffer& target) const;

#pragma endregion

private:
    // Draws source on target, blurred along step, in pixels.
    void _blur(const Framebuffer& source, const Framebuffer& target, glm::vec2 step) const;

    GpuDevice& _device;

    const RenderShaders& _shaders;

    GpuSampler _sampler;

    // The colors of the meshes, and their depths.
    Framebuffer _mask;

    // The mask blurred along x, then along y.
    Framebuffer _blurredAlongX;

    Framebuffer _halo;
};
