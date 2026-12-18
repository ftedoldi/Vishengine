#include "ParticleLineDrawer.h"

#include "Platform/Paths.h"
#include "Resources/ParticleLines.h"

#include <glad/gl.h>

#include <cstddef>
#include <cstdint>

namespace {

// Where the shader finds each buffer.
constexpr GLuint PositionBinding{0};
constexpr GLuint PreviousPositionBinding{1};
constexpr GLuint RadiusBinding{2};
constexpr GLuint ConstraintBinding{3};

// The ends of the line of a constraint, and of the three lines of the cross of a particle.
constexpr uint32_t VerticesPerConstraint{2};
constexpr uint32_t VerticesPerParticle{6};

// The block PushConstants of ParticleLineConstants.glsl (std140): a number takes the four bytes after a vec3.
struct ParticleLineConstants {
    glm::mat4 ViewProjection{};
    glm::vec3 Origin{};
    float Alpha{};
    glm::vec3 DebugColor{};
    uint32_t AreCrosses{};
};

static_assert(offsetof(ParticleLineConstants, Origin) == 64 && offsetof(ParticleLineConstants, Alpha) == 76 &&
              offsetof(ParticleLineConstants, DebugColor) == 80 && offsetof(ParticleLineConstants, AreCrosses) == 92 &&
              sizeof(ParticleLineConstants) == 96);

}

ParticleLineDrawer::ParticleLineDrawer()
    : _shader{Paths::GetShadersDirectory() / "ParticleLinesVertex.glsl", Paths::GetShadersDirectory() / "ParticleLinesFragment.glsl"} {
    glCreateVertexArrays(1, &_vao);
}

ParticleLineDrawer::~ParticleLineDrawer() {
    glDeleteVertexArrays(1, &_vao);
}

void ParticleLineDrawer::Draw(const ParticleLines& lines, const Transform& viewTransform, const glm::mat4& projectionMatrix) const {
    if (lines.PositionBuffer == 0 || (lines.ParticleCount == 0 && lines.ConstraintCount == 0)) {
        return;
    }
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PositionBinding, lines.PositionBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PreviousPositionBinding, lines.PreviousPositionBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, RadiusBinding, lines.RadiusBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ConstraintBinding, lines.ConstraintBuffer);

    _shader.UseProgram();
    ParticleLineConstants constants{.ViewProjection = projectionMatrix * viewTransform.ToMatrix(), .Origin = lines.Origin, .Alpha = lines.Alpha};
    glBindVertexArray(_vao);
    if (lines.ConstraintCount > 0 && lines.ConstraintBuffer != 0) {
        constants.AreCrosses = 0;
        constants.DebugColor = lines.ConstraintColor;
        _shader.SetPushConstants(constants);
        glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(lines.ConstraintCount * VerticesPerConstraint));
    }
    if (lines.ParticleCount > 0) {
        constants.AreCrosses = 1;
        constants.DebugColor = lines.ParticleColor;
        _shader.SetPushConstants(constants);
        glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(lines.ParticleCount * VerticesPerParticle));
    }
    glBindVertexArray(0);
}
