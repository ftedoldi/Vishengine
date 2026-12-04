#pragma once

#include "Coordinates/Transform.h"
#include "Shaders/Shader.h"

#include <glm/glm.hpp>

#include <cstdint>

struct ParticleLines;

// Draws the debug lines of the particles that are in buffers of the GPU (see ParticleLines) into the framebuffer that is bound:
// their ends are found there by a vertex shader, from the number of each vertex, so that nothing comes back to the CPU.
class ParticleLineDrawer {
public:
    ParticleLineDrawer();

    ~ParticleLineDrawer();

    ParticleLineDrawer(const ParticleLineDrawer&) = delete("owns an OpenGL vertex array");

    ParticleLineDrawer& operator=(const ParticleLineDrawer&) = delete("owns an OpenGL vertex array");

    ParticleLineDrawer(ParticleLineDrawer&&) = delete("owns an OpenGL vertex array");

    ParticleLineDrawer& operator=(ParticleLineDrawer&&) = delete("owns an OpenGL vertex array");

    // As seen with the given view and projection. It binds the buffers of the lines where its shader reads them: who had others
    // there binds them again.
    void Draw(const ParticleLines& lines, const Transform& viewTransform, const glm::mat4& projectionMatrix) const;

private:
    Shader _shader;

    // Without attributes: a draw call needs one all the same.
    uint32_t _vao{};
};
