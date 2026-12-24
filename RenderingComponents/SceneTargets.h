#pragma once

#include "AssetStores/Handle.h"
#include "Platform/Gpu/Framebuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "RenderingComponents/SceneTarget.h"

#include <map>

/**
 * \brief The SceneTarget of each view, by the framebuffer that the view is shown in.
 */
class SceneTargets {
public:
    /**
     * \brief Makes the targets of no view.
     * \param device The GPU device. It outlives the targets.
     */
    explicit SceneTargets(GpuDevice& device);

    /**
     * \brief Gives the target of a view, as large as the framebuffer: made now if the view has none.
     * \param output The handle to the framebuffer.
     * \param framebuffer The framebuffer. What it is cleared to is the light of the background.
     * \return The target. It lives as long as this object.
     */
    [[nodiscard]] SceneTarget& Prepare(Handle<Framebuffer> output, const Framebuffer& framebuffer);

    /**
     * \brief Finds the target of a view.
     * \param output The handle to the framebuffer that the view is shown in.
     * \return The target, null when no scene was ever drawn for that framebuffer.
     */
    [[nodiscard]] const SceneTarget* Find(Handle<Framebuffer> output) const;

private:
    GpuDevice& _device;

    std::map<Handle<Framebuffer>, SceneTarget> _targets{};
};
