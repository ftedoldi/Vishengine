#pragma once

#include "Platform/Framebuffer.h"
#include "RenderingComponents/RenderContext.h"
#include "Shaders/Shader.h"

#include <glm/glm.hpp>

#include <cstdint>

/**
 * @brief Colors the meshes of a view, over the image already drawn: see-through on the meshes, with a soft halo around them.
 *
 * Each frame: BeginMask(), then AddToMask() for each group of meshes with its color, then Draw(). See Docs/FrustumCullingView.md.
 */
class CullingOverlay {
public:
    CullingOverlay();

    ~CullingOverlay();

    CullingOverlay(const CullingOverlay&) = delete;

    CullingOverlay& operator=(const CullingOverlay&) = delete;

    CullingOverlay(CullingOverlay&&) = delete;

    CullingOverlay& operator=(CullingOverlay&&) = delete;

#pragma region Drawing

    /**
     * @brief Starts a mask with nothing in it.
     * @param size Size in pixels of the framebuffer that Draw() will draw on.
     */
    void BeginMask(glm::ivec2 size);

    /**
     * @brief Adds to the mask the instances of the view of the scene that is bound (GpuScene::BindForDrawing), as the camera set in
     * context sees them. A mesh covers the ones behind it; at the same depth, the one added last.
     * @param context Its scene, its materials and its textures.
     * @param color Color of these meshes.
     */
    void AddToMask(const RenderContext& context, glm::vec3 color) const;

    /**
     * @brief Draws the mask over the image of a framebuffer, which is left bound.
     * @param target Framebuffer of the size given to BeginMask().
     */
    void Draw(const Framebuffer& target) const;

#pragma endregion

private:
    Shader _maskShader;

    Shader _blurShader;

    Shader _overlayShader;

    // Colors of the meshes, and their depth.
    Framebuffer _mask;

    // The mask blurred along x, then along y.
    Framebuffer _blurredAlongX;
    Framebuffer _halo;

    // The full screen triangle has no vertex buffer, but OpenGL needs a vertex array to draw.
    uint32_t _emptyVertexArray{};
};
