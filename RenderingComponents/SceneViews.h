#pragma once

#include "Components/RenderingComponents.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"

#include <cstddef>
#include <cstdint>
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
 * \brief The views that a scene is drawn in, by number, and which one is being drawn.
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
     * \brief Makes all the numbers free again, for another frame. The views stay, with what they have.
     */
    void FreeAll();

    /**
     * \brief Gives a number that is free.
     * \return The number of the view. They are numbered from 0.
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
    GpuDevice& _device;

    std::vector<CulledView> _views{};

    // None when no view is being drawn.
    std::optional<std::size_t> _drawn{};

    std::size_t _acquiredCount{0};
};
