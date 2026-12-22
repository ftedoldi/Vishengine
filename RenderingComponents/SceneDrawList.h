#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/MaterialAsset.h"
#include "AssetStores/MaterialStore.h"
#include "AssetStores/MeshStore.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "RenderingComponents/SceneData.h"
#include "RenderingComponents/SceneDrawables.h"

#include <cstdint>
#include <span>
#include <vector>

/// @brief Commands with the same material, which are drawn by one call: only the textures are bound between a batch and the next.
struct DrawBatch {
    Handle<MaterialAsset> Material{};
    uint32_t FirstCommand{};
    uint32_t CommandCount{};
};

/// @brief The draw commands of a scene, one for each drawable, in batches, with what the shaders read of the drawables and of the materials.
class SceneDrawList {
public:
    explicit SceneDrawList(GpuDevice& device);

#pragma region Changes

    /// @brief Makes the commands and the batches again. Needed when the drawables change, or how many instances they have.
    void Rebuild(std::span<const Drawable> drawables, const MeshStore& meshes, const MaterialStore& materials);

    /// @brief Only the bounds of the meshes. Needed when a mesh changes shape.
    /// @pre The drawables are the ones of the last Rebuild().
    void UpdateBounds(std::span<const Drawable> drawables, const MeshStore& meshes);

    /// @brief Only the materials of the batches. Needed when a material changes.
    void UpdateMaterials(const MaterialStore& materials);

#pragma endregion

#pragma region Getters

    /// @brief The ones with a two-sided material are last, as they were when the commands were made.
    [[nodiscard]] const std::vector<DrawBatch>& GetBatches() const;

    [[nodiscard]] uint32_t GetCommandCount() const;

    /// @brief A VE::Scene::DrawCommand for each drawable with instances, all of them with none visible.
    [[nodiscard]] const GpuBuffer& GetCommandTemplateBuffer() const;

    /// @brief A VE::Scene::DrawableInfo for each drawable, by ID.
    [[nodiscard]] const GpuBuffer& GetDrawableInfoBuffer() const;

    /// @brief A VE::Scene::MaterialData for each batch.
    [[nodiscard]] const GpuBuffer& GetMaterialBuffer() const;

#pragma endregion

private:
    // Copies of what the buffers hold.
    std::vector<VE::Scene::DrawCommand> _commands{};

    std::vector<VE::Scene::DrawableInfo> _drawableInfos{};

    std::vector<DrawBatch> _batches{};

    GpuBuffer _commandTemplateBuffer;

    GpuBuffer _drawableInfoBuffer;

    GpuBuffer _materialBuffer;
};
