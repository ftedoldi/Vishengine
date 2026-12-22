#pragma once

#include "DataStructures/Box.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Platform/Gpu/GpuReadRequest.h"

#include <entt/entt.hpp>
#include <glm/mat4x4.hpp>

#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

/// @brief A cloth for ClothVertexWriter to write, as the shader reads it.
struct ClothToWrite {
    /// @brief From the space of the particles to the one of the vertices of the mesh.
    glm::mat4 ParticleToVertex{1.f};
    /// @brief Its place in the buffers of the particles, which are a grid, row after row.
    uint32_t FirstParticle{};
    /// @brief As many as its particles.
    uint32_t VertexCount{};
    /// @brief How many particles a row has.
    uint32_t Columns{};
    /// @brief Its place in the buffers of the vertices.
    uint32_t BaseVertex{};
};

/// @brief Where the particles are and where they were before the last step of the physics: a vec4 for each, of which xyz is read.
struct ClothParticleBuffers {
    const GpuBuffer& Positions;
    const GpuBuffer& PreviousPositions;
    /// @brief How far from where it was to where it is each particle is taken, from 0 to 1.
    float Alpha{1.f};
};

/// @brief The buffers of the vertices to write, three floats for each.
struct ClothVertexBuffers {
    const GpuBuffer& Positions;
    const GpuBuffer& Normals;
};

/// @brief The box that holds the vertices of a cloth, in the space of its mesh.
struct ClothBounds {
    entt::entity Owner{entt::null};
    Box Bounds{};
};

/// @brief Moves the vertices of cloths where their particles are, on the GPU. Only the boxes that hold them come back to the CPU, later.
class ClothVertexWriter {
public:
    /// @param device It outlives the writer.
    /// @param spirvDirectory Where the compiled shaders are.
    ClothVertexWriter(GpuDevice& device, const std::filesystem::path& spirvDirectory);

    ClothVertexWriter(const ClothVertexWriter&) = delete("owns a read of the GPU");

    ClothVertexWriter& operator=(const ClothVertexWriter&) = delete("owns a read of the GPU");

    ClothVertexWriter(ClothVertexWriter&&) = delete("owns a read of the GPU");

    ClothVertexWriter& operator=(ClothVertexWriter&&) = delete("owns a read of the GPU");

#pragma region Writing

    /// @brief Writes the positions and the normals of the vertices of the cloths.
    /// @param owners Whose each cloth is: it comes back with its box.
    void Write(std::span<const ClothToWrite> cloths, std::span<const entt::entity> owners, const ClothParticleBuffers& particles, const ClothVertexBuffers& vertices);

    /// @brief The boxes of the cloths of a Write(), in its order, once they are ready. Not of every Write(): none is asked for while others
    /// are awaited, so they may be some frames old.
    /// @return None until they are ready, and none once they have been taken. Valid until the next call.
    [[nodiscard]] std::span<const ClothBounds> TakeBounds();

#pragma endregion

private:
    GpuDevice& _device;

    GpuPipeline _pipeline;

    // The cloths of the last Write().
    GpuBuffer _clothBuffer;

    // What the shader finds of the boxes: see Bounds in the shader.
    GpuBuffer _boundsBuffer;

    // Pending when some boxes are awaited.
    GpuReadRequest _boundsReadback;

    // Whose the boxes that are awaited are.
    std::vector<entt::entity> _awaitedOwners{};

    // Scratch memory, kept from call to call.
    std::vector<uint32_t> _sortableBounds{};

    std::vector<ClothBounds> _bounds{};
};
