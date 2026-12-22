#pragma once

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "RenderingComponents/SceneData.h"

#include <entt/entt.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

/// @brief The entities that a scene draws, one after the other in a buffer of the GPU. Only the ones that changed are sent.
class SceneInstances {
public:
    explicit SceneInstances(GpuDevice& device);

#pragma region Changes

    /// @pre The entity is not among them.
    void Add(entt::entity entity, uint32_t drawableID);

    /// @brief Another instance may take its index.
    /// @pre The entity is among them.
    /// @return The drawable that it was drawn with.
    uint32_t Remove(entt::entity entity);

    /// @brief The transform of an entity changed.
    /// @pre The entity is among them.
    void MarkDirty(entt::entity entity);

    /// @brief Sends the ones that changed since the last call, where their WorldTransform is now.
    void Upload(const entt::registry& registry);

#pragma endregion

#pragma region Getters

    [[nodiscard]] bool Contains(entt::entity entity) const;

    [[nodiscard]] uint32_t GetCount() const;

    /// @brief The entity of an instance, by its index on the GPU.
    [[nodiscard]] entt::entity GetEntity(uint32_t index) const;

    /// @brief A VE::Scene::InstanceData for each.
    [[nodiscard]] const GpuBuffer& GetBuffer() const;

    /// @brief How many instances the last Upload() sent.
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
