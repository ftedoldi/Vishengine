#include "ParticleLineDrawer.h"

#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Paths.h"
#include "RenderingComponents/RenderFormats.h"
#include "Resources/ParticleLines.h"
#include "Shaders/GlslShaders/Bindings.h"

#include <cstddef>
#include <cstdint>

namespace {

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

ParticleLineDrawer::ParticleLineDrawer(GpuDevice& device)
    : _device{device},
      _pipeline{GpuPipeline::Graphics(device, Paths::GetSpirvDirectory() / "ParticleLinesVertex.spv", Paths::GetSpirvDirectory() / "ParticleLinesFragment.spv",
                                      {.Topology = GpuTopology::Lines, .ColorFormats = {VE::RenderFormats::Color}, .DepthFormat = VE::RenderFormats::Depth})} {}

void ParticleLineDrawer::Draw(const ParticleLines& lines, const Transform& viewTransform, const glm::mat4& projectionMatrix) const {
    if (lines.PositionBuffer == nullptr || (lines.ParticleCount == 0 && lines.ConstraintCount == 0)) {
        return;
    }
    auto& commands{_device.GetCommands()};
    commands.BindStorageBuffer(VE::Bindings::ParticleLinePositionBinding, *lines.PositionBuffer);
    commands.BindStorageBuffer(VE::Bindings::ParticleLinePreviousPositionBinding, *lines.PreviousPositionBuffer);
    commands.BindStorageBuffer(VE::Bindings::ParticleLineRadiusBinding, *lines.RadiusBuffer);
    if (lines.ConstraintBuffer != nullptr) {
        commands.BindStorageBuffer(VE::Bindings::ParticleLineConstraintBinding, *lines.ConstraintBuffer);
    }

    commands.Use(_pipeline);
    ParticleLineConstants constants{.ViewProjection = projectionMatrix * viewTransform.ToMatrix(), .Origin = lines.Origin, .Alpha = lines.Alpha};
    if (lines.ConstraintCount > 0 && lines.ConstraintBuffer != nullptr) {
        constants.AreCrosses = 0;
        constants.DebugColor = lines.ConstraintColor;
        commands.SetPushConstants(constants);
        commands.Draw(lines.ConstraintCount * VerticesPerConstraint);
    }
    if (lines.ParticleCount > 0) {
        constants.AreCrosses = 1;
        constants.DebugColor = lines.ParticleColor;
        commands.SetPushConstants(constants);
        commands.Draw(lines.ParticleCount * VerticesPerParticle);
    }
}
