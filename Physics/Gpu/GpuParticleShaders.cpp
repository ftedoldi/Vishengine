#include "GpuParticleShaders.h"

#include <glad/gl.h>

#include <type_traits>

namespace VE::GpuParticle {

// The header uses its own types, so that it needs no OpenGL: these are the same as the ones of OpenGL.
static_assert(std::is_same_v<GLuint, uint32_t>);
static_assert(sizeof(GLsizeiptr) == sizeof(std::ptrdiff_t));

void Dispatch(const uint32_t count) {
    glDispatchCompute((count + GroupSize - 1) / GroupSize, 1, 1);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
}

void SendBytes(const uint32_t buffer, const std::span<const std::byte> bytes) {
    glNamedBufferData(buffer, static_cast<GLsizeiptr>(bytes.size()), bytes.data(), GL_DYNAMIC_DRAW);
}

}
