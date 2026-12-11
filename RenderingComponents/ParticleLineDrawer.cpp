#include "ParticleLineDrawer.h"

#include "Platform/Paths.h"
#include "Resources/ParticleLines.h"

#include <glad/gl.h>

namespace {

// Where the shader finds each buffer.
constexpr GLuint PositionBinding{0};
constexpr GLuint PreviousPositionBinding{1};
constexpr GLuint RadiusBinding{2};
constexpr GLuint ConstraintBinding{3};

// The ends of the line of a constraint, and of the three lines of the cross of a particle.
constexpr uint32_t VerticesPerConstraint{2};
constexpr uint32_t VerticesPerParticle{6};

}

ParticleLineDrawer::ParticleLineDrawer()
    : _shader{Paths::GetShadersDirectory() / "ParticleLinesVertex.glsl", Paths::GetShadersDirectory() / "debug_fragment.glsl"} {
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
    _shader.SetUniformMat4("ViewProjection", projectionMatrix * viewTransform.ToMatrix());
    _shader.SetUniformVec3("Origin", lines.Origin);
    _shader.SetUniformFloat("Alpha", lines.Alpha);
    glBindVertexArray(_vao);
    if (lines.ConstraintCount > 0 && lines.ConstraintBuffer != 0) {
        _shader.SetBool("AreCrosses", false);
        _shader.SetUniformVec3("DebugColor", lines.ConstraintColor);
        glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(lines.ConstraintCount * VerticesPerConstraint));
    }
    if (lines.ParticleCount > 0) {
        _shader.SetBool("AreCrosses", true);
        _shader.SetUniformVec3("DebugColor", lines.ParticleColor);
        glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(lines.ParticleCount * VerticesPerParticle));
    }
    glBindVertexArray(0);
}
