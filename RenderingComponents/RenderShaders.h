#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"

#include <filesystem>

/**
 * \brief The pipelines that draw the scene and what is drawn over it, made for the formats of VE::RenderFormats.
 */
struct RenderShaders {
    /**
     * \brief Makes the pipelines. Throws when a shader cannot be read or used.
     * \param device The GPU device. It outlives the pipelines.
     * \param spirvDirectory The folder of the compiled shaders.
     * \param cullingShader The file of another culling shader, to use instead of the one in the folder. Empty for
     *  none.
     */
    RenderShaders(GpuDevice& device, const std::filesystem::path& spirvDirectory, const std::filesystem::path& cullingShader = {});

    GpuPipeline Scene;

    /**
     * \brief Draws what has holes in its textures: see MaterialAsset::HasHoles.
     */
    GpuPipeline SceneHoles;
    GpuPipeline Shadow;

    /**
     * \brief For the shadow maps too: what has holes in its textures.
     */
    GpuPipeline ShadowHoles;
    GpuPipeline Picking;

    /**
     * \brief For ToneMappingSystem: the light of a view as the image that is shown.
     */
    GpuPipeline ToneMapping;

    /**
     * \brief Gives a view the depths of its scene, for what is drawn over it.
     */
    GpuPipeline ViewDepth;

    /**
     * \brief Adds up the light of the blended surfaces, in any order: see "Transparency" in Docs/Rendering.md.
     */
    GpuPipeline SceneBlended;

    /**
     * \brief Covers the light of a view with the one of its blended surfaces.
     */
    GpuPipeline BlendedLayers;

    /**
     * \brief For GpuScene::Cull(). The only one that computes instead of drawing.
     */
    GpuPipeline Culling;

    /**
     * \brief Writes the copies of a mesh whose places are on the GPU as instances of the scene.
     */
    GpuPipeline Copying;

    /**
     * \brief For LineDrawer.
     */
    GpuPipeline Lines;

    /**
     * \brief For ParticleLineDrawer.
     */
    GpuPipeline ParticleLines;

    /**
     * \brief For CullingOverlay: the meshes in a flat color.
     */
    GpuPipeline CullingMask;

    /**
     * \brief For CullingOverlay: an image blurred in one direction.
     */
    GpuPipeline GaussianBlur;

    /**
     * \brief For CullingOverlay: the colors of the meshes, over what is there.
     */
    GpuPipeline CullingOverlay;
};
