#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/SlotMap.h"
#include "Platform/Gpu/Framebuffer.h"

#include <cstdint>
#include <memory>

/**
 * \brief Owns the framebuffers that the scene is drawn into. One that is added stays as long as the store.
 */
class FramebufferStore {
public:
#pragma region Framebuffers

    /**
     * \brief Adds a framebuffer.
     * \param framebuffer The framebuffer to keep, not null.
     * \return The handle to the framebuffer.
     */
    Handle<Framebuffer> Add(std::unique_ptr<Framebuffer> framebuffer);

    /**
     * \brief Finds a framebuffer.
     * \param handle The handle to the framebuffer.
     * \return The framebuffer, null if there is none. It lives as long as the store.
     */
    [[nodiscard]] const Framebuffer* Get(Handle<Framebuffer> handle) const;

    /**
     * \brief Gives another size to a framebuffer, which loses what was drawn on it. One of a fixed size stays as it
     *  is, and so does one that has that size already.
     * \param handle The handle to the framebuffer. Nothing happens if there is none.
     * \param width The new width, in texels.
     * \param height The new height, in texels.
     */
    void Resize(Handle<Framebuffer> handle, int32_t width, int32_t height);

#pragma endregion

private:
    SlotMap<std::unique_ptr<Framebuffer>, Framebuffer> _framebuffers{};
};
