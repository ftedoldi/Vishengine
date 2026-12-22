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

/**
 * \brief A cloth whose vertices are to be written: where its particles are, and where its vertices go.
 */
struct ClothToWrite {
    /**
     * \brief From the space of the particles to the one of the vertices of the mesh.
     */
    glm::mat4 ParticleToVertex{1.f};

    /**
     * \brief The place of its first particle in the buffers of the particles. The others follow as a grid, row after
     *  row.
     */
    uint32_t FirstParticle{};

    /**
     * \brief How many vertices it has: as many as its particles.
     */
    uint32_t VertexCount{};

    /**
     * \brief How many particles a row has.
     */
    uint32_t Columns{};

    /**
     * \brief The place of its first vertex in the buffers of the vertices.
     */
    uint32_t BaseVertex{};
};

/**
 * \brief Where the particles are and where they were before the last step of the physics: a vec4 for each, of which
 *  xyz is read.
 */
struct ClothParticleBuffers {
    const GpuBuffer& Positions;
    const GpuBuffer& PreviousPositions;

    /**
     * \brief How far from where it was to where it is each particle is taken, from 0 to 1.
     */
    float Alpha{1.f};
};

/**
 * \brief The buffers of the vertices to write, three floats for each.
 */
struct ClothVertexBuffers {
    const GpuBuffer& Positions;
    const GpuBuffer& Normals;
};

/**
 * \brief The box that holds the vertices of a cloth, in the space of its mesh.
 */
struct ClothBounds {
    /**
     * \brief The entity of the cloth.
     */
    entt::entity Owner{entt::null};
    Box Bounds{};
};

/**
 * \brief Moves the vertices of cloths where their particles are, on the GPU. Only the boxes that hold them come back
 *  to the CPU, later.
 */
class ClothVertexWriter {
public:
    /**
     * \brief Makes the writer. Throws when its shader cannot be read or used.
     * \param device The GPU device. It outlives the writer.
     * \param spirvDirectory The folder of the compiled shaders.
     */
    ClothVertexWriter(GpuDevice& device, const std::filesystem::path& spirvDirectory);

    ClothVertexWriter(const ClothVertexWriter&) = delete("owns a read of the GPU");

    ClothVertexWriter& operator=(const ClothVertexWriter&) = delete("owns a read of the GPU");

    ClothVertexWriter(ClothVertexWriter&&) = delete("owns a read of the GPU");

    ClothVertexWriter& operator=(ClothVertexWriter&&) = delete("owns a read of the GPU");

#pragma region Writing

    /**
     * \brief Writes the positions and the normals of the vertices of the cloths.
     * \param cloths The cloths to write. With none, nothing happens.
     * \param owners The entity of each cloth, in the same order. It comes back with the box of the cloth.
     * \param particles Where the particles of the cloths are.
     * \param vertices Where the vertices are written.
     */
    void Write(std::span<const ClothToWrite> cloths, std::span<const entt::entity> owners, const ClothParticleBuffers& particles, const ClothVertexBuffers& vertices);

    /**
     * \brief Gives the boxes of the cloths of an earlier Write(), in its order, once they are ready. It does not wait
     *  for them. They may be some frames old, and the ones of some writes never come.
     * \return The boxes. None until they are ready, and none once they have been taken. Valid until the next call.
     */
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
