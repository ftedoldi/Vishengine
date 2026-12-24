#pragma once

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "RenderingComponents/SceneData.h"

#include <entt/entt.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/**
 * \brief The entities that a scene draws, one after the other in a buffer of the GPU, which gets their changes only
 *  with Upload().
 */
class SceneInstances {
public:
    /**
     * \brief Makes the instances of an empty scene.
     * \param device The GPU device. It outlives the instances.
     */
    explicit SceneInstances(GpuDevice& device);

#pragma region Changes

    /**
     * \brief Adds an entity.
     * \param entity The entity to add. It is not among the instances, and has a WorldTransform by the next Upload().
     * \param drawableID The ID of the drawable that it is drawn with.
     * \param hiddenLayers A bit for each RenderLayer that does not draw it.
     */
    void Add(entt::entity entity, uint32_t drawableID, uint32_t hiddenLayers = 0);

    /**
     * \brief Takes an entity away. Another instance may take its index.
     * \param entity The entity to remove. It is among the instances.
     * \return The ID of the drawable that it was drawn with.
     */
    uint32_t Remove(entt::entity entity);

    /**
     * \brief Tells that the transform of an entity changed: the next Upload() sends it.
     * \param entity The entity that moved. It is among the instances.
     */
    void MarkDirty(entt::entity entity);

    /**
     * \brief Changes which layers do not draw an entity: the next Upload() sends it.
     * \param entity The entity to change. It is among the instances.
     * \param hiddenLayers A bit for each RenderLayer that does not draw it.
     */
    void SetHiddenLayers(entt::entity entity, uint32_t hiddenLayers);

    /**
     * \brief Sends the instances that changed since the last call, where their WorldTransform is now.
     * \param registry The registry of the scene.
     * \param extraCount How many more instances the buffer has room for, after these. They are not kept.
     */
    void Upload(const entt::registry& registry, uint32_t extraCount = 0);

#pragma endregion

#pragma region Getters

    /**
     * \brief Tells whether an entity is among the instances.
     * \param entity The entity to look for.
     * \return Whether the entity is among them.
     */
    [[nodiscard]] bool Contains(entt::entity entity) const;

    /**
     * \brief Tells how many instances there are.
     * \return The number of instances.
     */
    [[nodiscard]] uint32_t GetCount() const;

    /**
     * \brief Finds the entity of an instance.
     * \param index The index of the instance, less than GetCount().
     * \return The entity. The index is its own until an entity is removed.
     */
    [[nodiscard]] entt::entity GetEntity(uint32_t index) const;

    /**
     * \brief Gives all the instances as the CPU has them.
     * \return The instances, by index. The transforms are as of the last Upload(). Valid until one is added or removed.
     */
    [[nodiscard]] std::span<const VE::Scene::InstanceData> GetAll() const;

    /**
     * \brief Gives the instances as the shaders read them.
     * \return A VE::Scene::InstanceData for each, by index, as of the last Upload().
     */
    [[nodiscard]] const GpuBuffer& GetBuffer() const;

    /**
     * \brief Tells how many instances the last Upload() sent.
     * \return The number of instances, also of the ones that were sent without a change.
     */
    [[nodiscard]] uint32_t GetUploadedCount() const;

#pragma endregion

private:
    static constexpr uint32_t NoSlot{static_cast<uint32_t>(-1)};

    [[nodiscard]] uint32_t _findSlot(entt::entity entity) const;

    void _markSlotDirty(uint32_t slot);

    void _uploadSlots(std::size_t first, std::size_t count);

    // Copy of the instances on the GPU, and the entity each one belongs to.
    std::vector<VE::Scene::InstanceData> _instances{};

    std::vector<entt::entity> _entities{};

    // The place in _instances of an entity, by its index.
    std::vector<uint32_t> _slots{};

    std::vector<uint32_t> _dirtySlots{};

    std::vector<bool> _isSlotDirty{};

    GpuBuffer _buffer;

    uint32_t _uploadedCount{0};
};
