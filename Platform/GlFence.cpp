#include "GlFence.h"

#include <glad/gl.h>

#include <utility>

GlFence::GlFence(void* const sync) : _sync{sync} {}

GlFence::~GlFence() {
    if (_sync != nullptr) {
        glDeleteSync(static_cast<GLsync>(_sync));
    }
}

GlFence::GlFence(GlFence&& other) noexcept : _sync{std::exchange(other._sync, nullptr)} {}

GlFence& GlFence::operator=(GlFence&& other) noexcept {
    if (this != &other) {
        if (_sync != nullptr) {
            glDeleteSync(static_cast<GLsync>(_sync));
        }
        _sync = std::exchange(other._sync, nullptr);
    }
    return *this;
}

GlFence GlFence::Insert() {
    return GlFence{glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0)};
}

bool GlFence::IsSignalled() const {
    const auto state{glClientWaitSync(static_cast<GLsync>(_sync), GL_SYNC_FLUSH_COMMANDS_BIT, 0)};
    return state == GL_ALREADY_SIGNALED || state == GL_CONDITION_SATISFIED;
}
