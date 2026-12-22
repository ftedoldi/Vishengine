#pragma once

#include "AssetStores/Handle.h"
#include "AssetStores/SlotMap.h"
#include "Platform/Gpu/Framebuffer.h"

#include <cstdint>
#include <memory>

/// @brief Owns the framebuffers that the scene is drawn into.
class FramebufferStore {
public:
#pragma region Framebuffers

    Handle<Framebuffer> Add(std::unique_ptr<Framebuffer> framebuffer);

    /// @return Null if there is none.
    [[nodiscard]] const Framebuffer* Get(Handle<Framebuffer> handle) const;

    /// @brief See Framebuffer::Resize(): one of a fixed size stays as it is.
    void Resize(Handle<Framebuffer> handle, int32_t width, int32_t height);

#pragma endregion

private:
    SlotMap<std::unique_ptr<Framebuffer>, Framebuffer> _framebuffers{};
};
