#pragma once

#include "DataStructures/Box.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Platform/Gpu/GpuPipeline.h"
#include "Platform/Gpu/GpuReadRequest.h"

#include <entt/entt.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

/**
 * \brief An object made of particles whose vertices are to be written: where its particles are, and where its vertices
 *  go. The same layout as in the shaders (std430).
 */
struct WrittenObject {
    /**
     * \brief From the space of the particles to the one of the entity, both in meters.
     */
    glm::mat4 ParticleToEntity{1.f};

    /**
     * \brief The place of its first particle in the buffers of the particles. The others follow.
     */
    uint32_t FirstParticle{};

    uint32_t ParticleCount{};

    /**
     * \brief Of a cloth: how many particles a row has.
     */
    uint32_t Columns{};

    /**
     * \brief The place of its first vertex in the buffers of the vertices.
     */
    uint32_t BaseVertex{};

    /**
     * \brief The scale of the entity, which its mesh is drawn with: it is undone in the vertices, or the object would not
     *  be where its particles are.
     */
    glm::vec3 Scale{1.f};

    /**
     * \brief Of a rope: half its thickness, in meters.
     */
    float Radius{};

    /**
     * \brief The place of its mesh in the boxes of the meshes.
     */
    uint32_t MeshIndex{};

    std::array<uint32_t, 3> Padding{};
};

/**
 * \brief Where the particles are and where they were before the last step of the physics: a vec4 for each, of which
 *  xyz is read.
 */
struct ParticleSource {
    const GpuBuffer& Positions;
    const GpuBuffer& PreviousPositions;

    /**
     * \brief How far from where it was to where it is each particle is taken, from 0 to 1.
     */
    float Alpha{1.f};
};

/**
 * \brief The buffers of the meshes to write: the vertices, three floats for each, and the boxes.
 */
struct VertexTarget {
    const GpuBuffer& Positions;
    const GpuBuffer& Normals;

    /**
     * \brief As MeshStore::GetBoundsBuffer().
     */
    const GpuBuffer& MeshBounds;
};

/**
 * \brief The box that holds the vertices of an object, in the space of its mesh.
 */
struct ObjectBounds {
    entt::entity Owner{entt::null};
    Box Bounds{};
};

/**
 * \brief Moves the vertices of objects of a kind where their particles are, on the GPU, with the boxes that hold them. Only
 *  the boxes come back to the CPU, later.
 */
class ParticleVertexWriter {
public:
    /**
     * \brief Makes the writer. Throws when its shader cannot be read or used.
     * \param device The GPU device. It outlives the writer.
     * \param spirvDirectory The folder of the compiled shaders.
     * \param shader The file of the shader of the kind of objects: ClothVertices.spv or RopeVertices.spv.
     */
    ParticleVertexWriter(GpuDevice& device, const std::filesystem::path& spirvDirectory, std::string_view shader);

    ParticleVertexWriter(const ParticleVertexWriter&) = delete("owns a read of the GPU");

    ParticleVertexWriter& operator=(const ParticleVertexWriter&) = delete("owns a read of the GPU");

    ParticleVertexWriter(ParticleVertexWriter&&) = delete("owns a read of the GPU");

    ParticleVertexWriter& operator=(ParticleVertexWriter&&) = delete("owns a read of the GPU");

#pragma region Writing

    /**
     * \brief Writes the positions and the normals of the vertices of the objects, and the boxes of their meshes.
     * \param objects The objects to write. With none, nothing happens.
     * \param owners The entity of each object, in the same order. It comes back with the box of the object.
     * \param invocationCount How many invocations of the shader an object needs: the most that any of them does.
     * \param particles Where the particles of the objects are.
     * \param vertices Where the vertices are written.
     */
    void Write(std::span<const WrittenObject> objects, std::span<const entt::entity> owners, uint32_t invocationCount, const ParticleSource& particles,
               const VertexTarget& vertices);

    /**
     * \brief Gives the boxes of the objects of an earlier Write(), in its order, once they are ready. It does not wait
     *  for them. They may be some frames old, and the ones of some writes never come.
     * \return The boxes. None until they are ready, and none once they have been taken. Valid until the next call.
     */
    [[nodiscard]] std::span<const ObjectBounds> TakeBounds();

#pragma endregion

private:
    GpuDevice& _device;

    GpuPipeline _pipeline;

    GpuPipeline _boundsPipeline;

    // The objects of the last Write().
    GpuBuffer _objectBuffer;

    // What the shader finds of the boxes: see Bounds in the shaders.
    GpuBuffer _boundsBuffer;

    // Pending when some boxes are awaited.
    GpuReadRequest _boundsReadback;

    // Whose the boxes that are awaited are.
    std::vector<entt::entity> _awaitedOwners{};

    // Scratch memory, kept from call to call.
    std::vector<uint32_t> _sortableBounds{};

    std::vector<ObjectBounds> _bounds{};
};
