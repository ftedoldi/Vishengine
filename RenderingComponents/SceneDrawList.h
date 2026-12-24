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

/**
 * \brief Commands with the same material, which are drawn by one call: only the textures are bound between a batch and
 *  the next.
 */
struct DrawBatch {
    Handle<MaterialAsset> Material{};
    uint32_t FirstCommand{};
    uint32_t CommandCount{};
};

/**
 * \brief What a scene is drawn from: a command for each drawable, in batches, and what the shaders read of the
 *  drawables and of the materials.
 */
class SceneDrawList {
public:
    /**
     * \brief Makes a list with nothing to draw.
     * \param device The GPU device. It outlives the list.
     */
    explicit SceneDrawList(GpuDevice& device);

#pragma region Changes

    /**
     * \brief Makes the commands and the batches again. Needed when the drawables change, or how many instances they
     *  have.
     * \param drawables The drawables, by ID. The ones without instances, or whose mesh or material is gone, are not
     *  drawn.
     * \param meshes The store of the meshes.
     * \param materials The store of the materials.
     */
    void Rebuild(std::span<const Drawable> drawables, const MeshStore& meshes, const MaterialStore& materials);

    /**
     * \brief Takes only the bounds of the meshes again. Needed when a mesh changes shape.
     * \param drawables The drawables of the last Rebuild(), by ID.
     * \param meshes The store of the meshes.
     */
    void UpdateBounds(std::span<const Drawable> drawables, const MeshStore& meshes);

    /**
     * \brief Takes only the materials of the batches again. Needed when a material changes.
     * \param materials The store of the materials, which still has the ones of the last Rebuild().
     */
    void UpdateMaterials(const MaterialStore& materials);

#pragma endregion

#pragma region Getters

    /**
     * \brief Gives the batches, one for each material.
     * \return The batches, in the order of SurfaceKind, and in each kind the two-sided ones after the others, as they were at
     *  the last Rebuild().
     */
    [[nodiscard]] const std::vector<DrawBatch>& GetBatches() const;

    /**
     * \brief Tells how many commands there are.
     * \return The number of commands: one for each drawable that is drawn.
     */
    [[nodiscard]] uint32_t GetCommandCount() const;

    /**
     * \brief Finds the command that draws a drawable.
     * \param drawableID The ID of the drawable, as it was at the last Rebuild().
     * \return The command, with no instances, or null when the drawable is not drawn. Valid until the next Rebuild().
     */
    [[nodiscard]] const VE::Scene::DrawCommand* FindCommand(uint32_t drawableID) const;

    /**
     * \brief Gives the commands as they are before anything is found to be visible.
     * \return A VE::Scene::DrawCommand for each, with no instances. Without storage until there is something to draw.
     */
    [[nodiscard]] const GpuBuffer& GetCommandTemplateBuffer() const;

    /**
     * \brief Gives what the shaders read of the drawables.
     * \return A VE::Scene::DrawableInfo for each, by ID. Without storage until there is something to draw.
     */
    [[nodiscard]] const GpuBuffer& GetDrawableInfoBuffer() const;

    /**
     * \brief Gives what the shaders read of the materials.
     * \return A VE::Scene::MaterialData for each batch, in their order. Without storage until there is something to
     *  draw.
     */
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
