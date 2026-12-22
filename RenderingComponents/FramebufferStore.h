#pragma once

#include "AssetStores/SlotMap.h"
#include "Platform/Gpu/Framebuffer.h"

#include <cstdint>
#include <memory>

// Owns the framebuffers the scene is drawn into.
class FramebufferStore {
public:
#pragma region Framebuffers

    Handle<Framebuffer> Add(std::unique_ptr<Framebuffer> framebuffer);

    // Null if there is none.
    [[nodiscard]] const Framebuffer* Get(Handle<Framebuffer> handle) const;

    // Resizes one framebuffer (a no-op for fixed-size framebuffers, such as the shadow map).
    void Resize(Handle<Framebuffer> handle, int32_t width, int32_t height);

#pragma endregion

private:
    SlotMap<std::unique_ptr<Framebuffer>, Framebuffer> _framebuffers{};
};
