#pragma once

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "RenderingComponents/SceneData.h"
#include "RenderingComponents/SceneDrawables.h"
#include "Resources/InstancedMeshes.h"

#include <entt/entt.hpp>

#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief The instances of a scene that an InstancedMesh stands for.
 */
struct DrawnInstances {
    DrawableKey Key{};

    /**
     * \brief The ID of the drawable.
     */
    uint32_t DrawableID{};
    uint32_t Count{};
    entt::entity Owner{entt::null};

    /**
     * \brief A bit for each RenderLayer that does not draw them.
     */
    uint32_t HiddenLayers{};
};

/**
 * \brief The instances of a scene that are no entities: the ones of InstancedMeshes. They come after the ones of the
 *  entities, and are written anew in every frame.
 */
class SceneInstancedMeshes {
public:
    /**
     * \brief Makes the ones of an empty scene.
     * \param device The GPU device. It outlives this.
     */
    explicit SceneInstancedMeshes(GpuDevice& device);

    /**
     * \brief Takes the instances of a frame, in place of the ones before.
     * \param instanced What is drawn many times.
     * \param registry The registry of the scene, for the layers that do not draw them.
     * \param drawables The drawables of the scene, which count these instances too.
     * \return Whether the drawables, or how many instances they have, changed.
     */
    [[nodiscard]] bool Take(const InstancedMeshes& instanced, const entt::registry& registry, SceneDrawables& drawables);

    /**
     * \brief Writes the instances that were taken.
     * \param instanced What Take() was given.
     * \param instances A VE::Scene::InstanceData for each instance of the scene, with room for these.
     * \param firstInstance The index of the first of these.
     * \param shader The pipeline that writes the ones whose positions are on the GPU: RenderShaders::Instancing.
     */
    void Write(const InstancedMeshes& instanced, const GpuBuffer& instances, uint32_t firstInstance, const GpuPipeline& shader);

    /**
     * \brief Gives what is drawn many times, in the order of the instances.
     * \return One for each InstancedMesh. Valid until the next Take().
     */
    [[nodiscard]] std::span<const DrawnInstances> GetAll() const;

    /**
     * \brief Tells how many instances there are.
     * \return The number of instances that are no entities.
     */
    [[nodiscard]] uint32_t GetCount() const;

    /**
     * \brief Finds the entity that an instance belongs to.
     * \param index The index of the instance among these, less than GetCount().
     * \return The entity.
     */
    [[nodiscard]] entt::entity FindOwner(uint32_t index) const;

private:
    // The ones whose positions are here.
    void _writeInstances(const InstancedMeshes& instanced, const GpuBuffer& instances, uint32_t firstInstance);

    // The ones whose positions are on the GPU.
    void _dispatch(const InstancedMeshes& instanced, const GpuBuffer& instances, uint32_t firstInstance, const GpuPipeline& shader) const;

    GpuDevice& _device;

    std::vector<DrawnInstances> _drawn{};

    uint32_t _count{0};

    // Scratch memory, kept from frame to frame.
    std::vector<DrawnInstances> _taken{};

    std::vector<VE::Scene::InstanceData> _instances{};
};
