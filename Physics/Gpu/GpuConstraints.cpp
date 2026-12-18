#include "GpuConstraints.h"

#include "Physics/Gpu/GpuParticleShaders.h"
#include "Platform/GpuCommands.h"
#include "Platform/GpuDevice.h"
#include "Shaders/GlslShaders/Bindings.h"

#include <cstddef>
#include <cstdint>

namespace {

// What the shader reads each as.
static_assert(sizeof(DistanceConstraint) == 16);

// The block PushConstants of ParticleConstraints.glsl (std140): the constraints of a dispatch, where they begin and how many.
struct SolveConstants {
    uint32_t FirstConstraint{};
    uint32_t ConstraintCount{};
};

static_assert(offsetof(SolveConstants, FirstConstraint) == 0 && offsetof(SolveConstants, ConstraintCount) == 4);

}

GpuConstraints::GpuConstraints(GpuDevice& device, const std::filesystem::path& spirvDirectory)
    : _device{device},
      _pipeline{GpuPipeline::Compute(device, spirvDirectory / "ParticleConstraints.spv")},
      _sortedBuffer{device, GpuBufferUsage::Storage, VE::GpuParticle::PlaceholderBytes},
      _drawnBuffer{device, GpuBufferUsage::Storage} {}

#pragma region Constraints

ConstraintRange GpuConstraints::Add(const std::span<const DistanceConstraint> constraints, const std::span<const float> inverseMasses) {
    _isDrawnBufferStale = true;
    return _constraints.Add(constraints, inverseMasses);
}

void GpuConstraints::Remove(const ConstraintRange constraints) {
    _isDrawnBufferStale = true;
    _constraints.Remove(constraints);
}

void GpuConstraints::FreeParticleColors(const ParticleRange particles) {
    _constraints.FreeParticleColors(particles);
}

#pragma endregion

#pragma region Steps

void GpuConstraints::Upload() {
    if (const auto sorted{_constraints.SortByColor()}; sorted.WasSortedNow && !sorted.Constraints.empty()) {
        _sortedBuffer.SetData(sorted.Constraints);
    }
}

void GpuConstraints::Bind() const {
    _device.GetCommands().BindStorageBuffer(VE::Bindings::ParticleConstraintBinding, _sortedBuffer);
}

uint32_t GpuConstraints::Solve() {
    const auto colorStarts{_constraints.SortByColor().ColorStarts};
    uint32_t dispatchCount{0};
    auto& commands{_device.GetCommands()};
    commands.Use(_pipeline);
    for (uint32_t color{0}; color < VE::Constraint::SerialColor; ++color) {
        if (const auto count{colorStarts[color + 1] - colorStarts[color]}; count > 0) {
            commands.SetPushConstants(SolveConstants{.FirstConstraint = colorStarts[color], .ConstraintCount = count});
            VE::GpuParticle::Dispatch(commands, count);
            ++dispatchCount;
        }
    }
    // The ones of the serial color share particles: one after the other.
    for (auto constraint{colorStarts[VE::Constraint::SerialColor]}; constraint < colorStarts[VE::Constraint::SerialColor + 1]; ++constraint) {
        commands.SetPushConstants(SolveConstants{.FirstConstraint = constraint, .ConstraintCount = 1});
        VE::GpuParticle::Dispatch(commands, 1);
        ++dispatchCount;
    }
    return dispatchCount;
}

#pragma endregion

#pragma region Getters

std::span<const DistanceConstraint> GpuConstraints::Get() const {
    return _constraints.Get();
}

uint32_t GpuConstraints::GetColorCount() const {
    return _constraints.GetColorCount();
}

const GpuBuffer& GpuConstraints::GetDrawnBuffer() {
    if (_isDrawnBufferStale) {
        _drawnBuffer.SetData(_constraints.Get());
        _isDrawnBufferStale = false;
    }
    return _drawnBuffer;
}

#pragma endregion
