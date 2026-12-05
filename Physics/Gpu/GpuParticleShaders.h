#pragma once

#include <glad/gl.h>

#include <cstdint>
#include <span>

// What the parts of the GpuParticleSolver and the Particle*.glsl shaders agree on.
namespace VE::GpuParticle {

// As local_size_x in the shaders.
constexpr uint32_t GroupSize{64};

// Where the shaders find each storage buffer.
constexpr GLuint PositionBinding{0};
constexpr GLuint VelocityBinding{1};
constexpr GLuint CorrectionBinding{2};
constexpr GLuint ConstraintBinding{3};
constexpr GLuint FixedMoveBinding{4};
constexpr GLuint ColliderBinding{5};
constexpr GLuint LinkBinding{6};
constexpr GLuint HeadBinding{7};
// Of the contact shaders, which have no constraints and no fixed particles to move.
constexpr GLuint MovedBinding{ConstraintBinding};
constexpr GLuint ContactPositionBinding{FixedMoveBinding};
// In the shader of the regions, the same.
constexpr GLuint RegionBinding{ConstraintBinding};

// The uniform buffer of ParticleStep.glsl.
constexpr GLuint StepBinding{0};

// As in ParticleCells.glsl.
constexpr uint32_t NoParticle{0xFFFFFFFF};
constexpr uint32_t LinksPerParticle{8};
constexpr uint32_t SearchesBit{0x80000000};

// Of a buffer that holds nothing yet: it needs some storage to be bound.
constexpr GLsizeiptr PlaceholderBytes{32};

// Runs the compute shader in use on count elements, and makes what it wrote visible to the next one.
void Dispatch(uint32_t count);

// Replaces what a buffer holds.
template<typename Element>
void Send(const GLuint buffer, const std::span<const Element> elements) {
    glNamedBufferData(buffer, static_cast<GLsizeiptr>(elements.size_bytes()), elements.data(), GL_DYNAMIC_DRAW);
}

}
