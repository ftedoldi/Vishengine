#pragma once

#include "AssetStores/Handle.h"
#include "Components/RenderingComponents.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

/**
 * \brief What the culling found for a view of a scene.
 */
struct CulledView {
    /**
     * \brief A VE::Scene::DrawCommand for each drawable, with how many instances are visible.
     */
    GpuBuffer Commands;

    /**
     * \brief The indices of the visible instances, grouped by drawable.
     */
    GpuBuffer VisibleInstances;

    /**
     * \brief The bit of the layer that the view was culled for, 0 before that.
     */
    uint32_t LayerBit{0};
};

/**
 * \brief The views that a scene is drawn in, by number, and which one is being drawn. The ones that are shown somewhere are
 *  the same in every frame, the others are used again for something else.
 */
class SceneViews {
public:
    /**
     * \brief Makes no views.
     * \param device The GPU device. It outlives the views.
     */
    explicit SceneViews(GpuDevice& device);

#pragma region Frame

    /**
     * \brief Makes the numbers that Acquire() gave free again, for another frame.
     */
    void FreeAll();

    /**
     * \brief Gives the number of the view that is shown in a framebuffer. The view keeps what it has from a frame to the next.
     * \param output The handle to the framebuffer.
     * \return The number of the view, the same at every call.
     */
    [[nodiscard]] std::size_t Prepare(Handle<Framebuffer> output);

    /**
     * \brief Gives a view for something that is done once, until FreeAll().
     * \return The number of the view, which nobody else has.
     */
    [[nodiscard]] std::size_t Acquire();

    /**
     * \brief Gives a view that is about to be culled, made now if there is none. No view is being drawn any more: the
     *  culling binds buffers of its own.
     * \param view The number of the view: one that was acquired, or any other small number.
     * \param layer The layer that it is culled for.
     * \return The view. Valid until the next call.
     */
    [[nodiscard]] CulledView& BeginCulling(std::size_t view, RenderLayer layer);

    /**
     * \brief Makes a view the one that is being drawn.
     * \param view The number of a view that has been culled.
     * \return The view.
     */
    const CulledView& BeginDrawing(std::size_t view);

#pragma endregion

#pragma region Getters

    /**
     * \brief Gives the view that is being drawn. There is one after BeginDrawing(), until the next BeginCulling().
     * \return The view.
     */
    [[nodiscard]] const CulledView& GetDrawn() const;

    /**
     * \brief Finds a view.
     * \param view The number of the view.
     * \return The view, null when it was never culled.
     */
    [[nodiscard]] const CulledView* Find(std::size_t view) const;

#pragma endregion

private:
    // Makes the views up to a number.
    void _makeUpTo(std::size_t view);

    GpuDevice& _device;

    std::vector<CulledView> _views{};

    // The ones that are shown in a framebuffer.
    std::map<Handle<Framebuffer>, std::size_t> _shown{};

    // The others, of which the first _acquiredCount are taken.
    std::vector<std::size_t> _temporary{};

    std::size_t _acquiredCount{0};

    // None when no view is being drawn.
    std::optional<std::size_t> _drawn{};
};
