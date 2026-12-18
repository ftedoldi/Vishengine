#include "GpuReadback.h"

#include <glad/gl.h>

#include <cassert>
#include <utility>

namespace {

struct GlTexelFormat {
    GLenum Format{};
    GLenum Type{};
};

// Both formats are four bytes a texel.
constexpr std::size_t TexelBytes{4};

GlTexelFormat ToGl(const GpuReadback::TexelFormat format) {
    switch (format) {
        case GpuReadback::TexelFormat::UnsignedInteger: return {GL_RED_INTEGER, GL_UNSIGNED_INT};
        case GpuReadback::TexelFormat::Depth:           return {GL_DEPTH_COMPONENT, GL_FLOAT};
    }
    std::unreachable();
}

// What the shaders wrote must be there before the buffer is copied or read.
void WaitForShadersToWrite() {
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
}

}

#pragma region A read that does not wait

void GpuReadback::Request(const GlBuffer& buffer, const std::size_t offset, const std::size_t bytes) {
    assert(!_fence && bytes > 0);
    if (_staging.GetId() == 0) {
        _staging = GlBuffer::Create();
    }
    WaitForShadersToWrite();
    // Made for reading, so that the driver keeps it in memory of the CPU from the start: a buffer that a shader writes and the CPU
    // reads is moved there by it, with a warning.
    glNamedBufferData(_staging.GetId(), static_cast<GLsizeiptr>(bytes), nullptr, GL_STREAM_READ);
    glCopyNamedBufferSubData(buffer.GetId(), _staging.GetId(), static_cast<GLintptr>(offset), 0, static_cast<GLsizeiptr>(bytes));
    _fence = GlFence::Insert();
    _requestedBytes = bytes;
}

bool GpuReadback::IsPending() const {
    return _fence.has_value();
}

bool GpuReadback::IsReady() const {
    return _fence && _fence->IsSignalled();
}

#pragma endregion

void GpuReadback::_readBytes(const GlBuffer& buffer, const std::size_t offset, const std::span<std::byte> bytes) {
    if (bytes.empty()) {
        return;
    }
    WaitForShadersToWrite();
    glGetNamedBufferSubData(buffer.GetId(), static_cast<GLintptr>(offset), static_cast<GLsizeiptr>(bytes.size()), bytes.data());
}

void GpuReadback::_readTexel(const uint32_t texture, const TexelFormat format, const std::span<std::byte> texel) {
    assert(texel.size() == TexelBytes);
    const auto [glFormat, glType]{ToGl(format)};
    glGetTextureSubImage(texture, 0, 0, 0, 0, 1, 1, 1, glFormat, glType, static_cast<GLsizei>(texel.size()), texel.data());
}

void GpuReadback::_takeBytes(const std::span<std::byte> bytes) {
    assert(_fence && bytes.size() <= _requestedBytes);
    // Reading the buffer waits for the copy, if the GPU has not made it.
    glGetNamedBufferSubData(_staging.GetId(), 0, static_cast<GLsizeiptr>(bytes.size()), bytes.data());
    _fence.reset();
}
