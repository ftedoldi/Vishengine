#include "GpuFixedMoves.h"

#include "Platform/Gpu/GpuCommands.h"
#include "Shaders/GlslShaders/Common/Bindings.h"

#include <algorithm>
#include <cassert>

namespace {

// The block PushConstants of ParticleFixedMoves.glsl (std140).
struct FixedMoveConstants {
    float Progress{};
};

}

GpuFixedMoves::GpuFixedMoves(GpuDevice& device, const std::filesystem::path& spirvDirectory)
    : _device{device}, _pipeline{GpuPipeline::Compute(device, spirvDirectory / "ParticleFixedMoves.spv")}, _buffer{device, GpuBufferUsage::Storage} {
    static_assert(sizeof(Move) == 32);
}

#pragma region Moves

void GpuFixedMoves::Add(const uint32_t particle, const glm::vec3 start, const glm::vec3 target) {
    assert(_moves.empty() || _moves.back().Particle != particle);
    _moves.push_back({.Start = start, .Particle = particle, .Target = target});
}

void GpuFixedMoves::Remove(const ParticleRange particles) {
    std::erase_if(_moves, [&](const Move& move) { return particles.Contains(move.Particle); });
}

void GpuFixedMoves::Clear() {
    _moves.clear();
}

void GpuFixedMoves::Translate(const glm::vec3 offset) {
    for (Move& move : _moves) {
        move.Start += offset;
        move.Target += offset;
    }
}

uint32_t GpuFixedMoves::GetCount() const {
    return static_cast<uint32_t>(_moves.size());
}

bool GpuFixedMoves::ContainsAnyOf(const ParticleRange particles) const {
    return std::ranges::any_of(_moves, [&](const Move& move) { return particles.Contains(move.Particle); });
}

#pragma endregion

#pragma region Steps

void GpuFixedMoves::BeginStep() {
    if (!_moves.empty()) {
        _buffer.SetData(_moves);
    }
}

void GpuFixedMoves::Bind() const {
    _device.GetCommands().BindStorageBuffer(VE::Bindings::ParticleFixedMoveBinding, _buffer);
}

uint32_t GpuFixedMoves::Advance(const float progress) {
    if (_moves.empty()) {
        return 0;
    }
    auto& commands{_device.GetCommands()};
    commands.Use(_pipeline);
    commands.SetPushConstants(FixedMoveConstants{.Progress = progress});
    commands.DispatchFor(GetCount());
    return 1;
}

void GpuFixedMoves::EndStep(GpuParticleBuffers& particles) {
    for (const Move& move : _moves) {
        particles.SetFixedPosition(move.Particle, move.Target);
    }
    Clear();
}

#pragma endregion
