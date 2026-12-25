#pragma once

#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuImage.h"

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

/**
 * \brief What the scene of a view is drawn on before it becomes an image: its color is light, linear and as bright as it
 *  is, with VE::Scene::SampleCount samples for each texel so that the edges are smooth.
 */
class SceneTarget {
public:
    /**
     * \brief Makes the images of a view.
     * \param device The GPU device. It outlives the target.
     * \param size The width and the height of the view, in texels.
     * \param background The light where nothing is drawn.
     */
    SceneTarget(GpuDevice& device, glm::ivec2 size, glm::vec4 background);

    /**
     * \brief Makes the images as large as the view. Nothing happens when they are.
     * \param size The width and the height of the view, in texels.
     */
    void Resize(glm::ivec2 size);

    /**
     * \brief Makes the next draws be on the depths and the normals of the scene, with nothing there.
     */
    void BindPrepass() const;

    /**
     * \brief Makes the next draws be on the color of the scene, cleared to the background, with the depths that the prepass
     *  drew.
     */
    void BindColor() const;

    /**
     * \brief Makes the next draws be where the blended surfaces add up, with nothing there, behind what is drawn already.
     *  The images are made the first time: see "Transparency" in Docs/Rendering.md.
     */
    void BindBlended();

#pragma region Getters

    /**
     * \brief Gives the color of the scene: light, not what is shown yet.
     * \return The image, whose texels have several samples.
     */
    [[nodiscard]] const GpuImage& GetColor() const;

    /**
     * \brief Gives the depths of the scene.
     * \return The image, whose texels have several samples.
     */
    [[nodiscard]] const GpuImage& GetDepth() const;

    /**
     * \brief Gives where the surfaces of the scene face, in the space of the view: see Scene/NormalEncoding.glsl.
     * \return The image, whose texels have several samples. It means something only where there is a surface.
     */
    [[nodiscard]] const GpuImage& GetNormal() const;

    /**
     * \brief Gives the color of the blended surfaces, added up. Its alpha is how much of what is behind them is seen.
     * \return The image, whose texels have several samples. It means something only after BindBlended().
     */
    [[nodiscard]] const GpuImage& GetAccumulatedColor() const;

    /**
     * \brief Gives the weights of the blended surfaces, added up: what their color is to be divided by.
     * \return The image, whose texels have several samples. It means something only after BindBlended().
     */
    [[nodiscard]] const GpuImage& GetAccumulatedWeight() const;

#pragma endregion

private:
    GpuDevice& _device;

    // The color, the normals and the depths. They are not all drawn at once.
    Framebuffer _opaque;

    // Of a texel until something is blended. Its depths are the ones of the other.
    Framebuffer _blended;
};
