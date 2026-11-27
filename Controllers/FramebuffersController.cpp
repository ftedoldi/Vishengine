#include "FramebuffersController.h"

#include <cassert>

void FramebuffersController::AddFramebuffer(const FramebufferID framebufferID, std::unique_ptr<Framebuffer> framebuffer) {
    _framebufferIDToFramebuffer.emplace(framebufferID, std::move(framebuffer));
}

const Framebuffer* FramebuffersController::GetFramebuffer(const FramebufferID framebufferID) const {
    assert(_framebufferIDToFramebuffer.contains(framebufferID));
    return _framebufferIDToFramebuffer.find(framebufferID)->second.get();
}

void FramebuffersController::Resize(const FramebufferID framebufferID, const int32_t width, const int32_t height) {
    if (const auto it{_framebufferIDToFramebuffer.find(framebufferID)}; it != _framebufferIDToFramebuffer.end()) {
        it->second->Resize(width, height);
    }
}