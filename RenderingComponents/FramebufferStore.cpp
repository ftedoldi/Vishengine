#include "FramebufferStore.h"

#include <utility>

#pragma region Framebuffers

Handle<Framebuffer> FramebufferStore::Add(std::unique_ptr<Framebuffer> framebuffer) {
    return _framebuffers.Add(std::move(framebuffer));
}

const Framebuffer* FramebufferStore::Get(const Handle<Framebuffer> handle) const {
    const auto* const framebuffer{_framebuffers.Get(handle)};
    return framebuffer ? framebuffer->get() : nullptr;
}

void FramebufferStore::Resize(const Handle<Framebuffer> handle, const int32_t width, const int32_t height) {
    if (auto* const framebuffer{_framebuffers.Get(handle)}) {
        (*framebuffer)->Resize(width, height);
    }
}

#pragma endregion
