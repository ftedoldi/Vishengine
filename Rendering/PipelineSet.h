#pragma once

#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"

#include <filesystem>

/**
 * \brief The pipelines that draw the scene and what is drawn over it, made for the formats of VE::RenderFormats.
 */
struct PipelineSet {
    /**
     * \brief Makes the pipelines. Throws when a shader cannot be read or used.
     * \param device The GPU device. It outlives the pipelines.
     * \param spirvDirectory The folder of the compiled shaders.
     * \param cullingShader The file of another culling shader, to use instead of the one in the folder. Empty for
     *  none.
     */
    PipelineSet(GpuDevice& device, const std::filesystem::path& spirvDirectory, const std::filesystem::path& cullingShader = {});

    /**
     * \brief For DepthPrepassSystem: the depths and the normals of the opaque surfaces.
     */
    GpuPipeline DepthPrepass;

    /**
     * \brief For the prepass too: the masked surfaces, see AlphaMode.
     */
    GpuPipeline DepthPrepassMasked;

    /**
     * \brief Lights the opaque surfaces that the prepass drew: only where their depths are.
     */
    GpuPipeline Scene;

    /**
     * \brief Lights the masked ones.
     */
    GpuPipeline SceneMasked;
    GpuPipeline Shadow;

    /**
     * \brief For the shadow maps too: the masked surfaces.
     */
    GpuPipeline ShadowMasked;
    GpuPipeline Picking;

    /**
     * \brief Draws the sky where the prepass drew nothing.
     */
    GpuPipeline Sky;

    /**
     * \brief Draws the disk of the sun over the sky.
     */
    GpuPipeline Sun;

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
     * \brief Puts the light of the blended surfaces over the one of a view, once it is all added up.
     */
    GpuPipeline CompositeBlended;

    /**
     * \brief For GpuScene::Cull(). This one and the next ones compute instead of drawing.
     */
    GpuPipeline Culling;

    /**
     * \brief For DepthPyramids: a level from the one before, or from depths with one sample.
     */
    GpuPipeline ReduceDepth;

    /**
     * \brief For DepthPyramids: the first level from the depths of a scene.
     */
    GpuPipeline ReduceDepthSamples;

    /**
     * \brief For AtmosphereTables: the three tables, each made from the ones before.
     */
    GpuPipeline WriteTransmittance;
    GpuPipeline WriteMultipleScattering;
    GpuPipeline WriteSkyView;

    /**
     * \brief For Sky: the light that comes from each direction.
     */
    GpuPipeline WriteEnvironmentMap;

    /**
     * \brief For Sky too: the ambient light, from the light of each direction.
     */
    GpuPipeline ProjectIrradiance;

    /**
     * \brief Writes the instances of InstancedMeshes whose positions are on the GPU among the ones of the scene.
     */
    GpuPipeline Instancing;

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
