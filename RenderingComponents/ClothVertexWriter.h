#pragma once

#include "DataStructures/Box.h"
#include "Platform/GlBuffer.h"
#include "Platform/GlFence.h"
#include "Shaders/Shader.h"

#include <entt/entt.hpp>
#include <glm/mat4x4.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <vector>

// A cloth for ClothVertexWriter to write, as the shader reads it.
struct ClothToWrite {
    // From the space of the particles to the one of the vertices of the mesh.
    glm::mat4 ParticleToVertex{1.f};

    // Its first particle in the buffers of the particles: a grid, row after row.
    uint32_t FirstParticle{};

    // As many as its particles.
    uint32_t VertexCount{};

    // How many particles a row has.
    uint32_t Columns{};

    // Its first vertex in the buffers of the vertices.
    uint32_t BaseVertex{};
};

// The names of two OpenGL buffers with a vec4 for each particle, of which xyz is where it is and where it was before the last step
// of the physics: a vertex goes Alpha of the way from the second to the first.
struct ClothParticleBuffers {
    uint32_t Positions{};
    uint32_t PreviousPositions{};
    float Alpha{1.f};
};

// The names of the OpenGL buffers with the positions and the normals of the vertices, three floats for each.
struct ClothVertexBuffers {
    uint32_t Positions{};
    uint32_t Normals{};
};

// The box that holds the vertices of a cloth, in the space of its mesh: what ClothVertexWriter reads back.
struct ClothBounds {
    entt::entity Owner{entt::null};
    Box Bounds{};
};

// Moves the vertices of the meshes of the cloths where their particles are, on the GPU: the particles are in buffers there (the ones
// of the solver that simulates them), the vertices too (the ones of MeshStore), and neither comes to the CPU. A compute shader
// (ClothVertices.glsl) writes the positions and the normals of all the cloths at once, and the box that holds the vertices of each,
// which is the only thing that is read back: later, when the GPU has made it, so that nothing waits for it.
// It needs an OpenGL 4.6 context from when it is made to when it is destroyed.
class ClothVertexWriter {
public:
    // shadersDirectory: where its compute shader is.
    explicit ClothVertexWriter(const std::filesystem::path& shadersDirectory);

    ClothVertexWriter(const ClothVertexWriter&) = delete("owns an OpenGL fence");

    ClothVertexWriter& operator=(const ClothVertexWriter&) = delete("owns an OpenGL fence");

    ClothVertexWriter(ClothVertexWriter&&) = delete("owns an OpenGL fence");

    ClothVertexWriter& operator=(ClothVertexWriter&&) = delete("owns an OpenGL fence");

#pragma region Writing

    // Writes the vertices and the normals of the cloths. It does not wait for the GPU.
    // owners: whose each cloth is, which comes back with its box.
    void Write(std::span<const ClothToWrite> cloths, std::span<const entt::entity> owners, const ClothParticleBuffers& particles, const ClothVertexBuffers& vertices);

    // The boxes that hold the vertices a Write() wrote, with the owners it was given and in its order, when the GPU has made them:
    // none until then, and none once they have been taken. Not of every Write(): the calls made while some boxes are still to come
    // ask for none, so the boxes may be some frames old. It does not wait for the GPU. Valid until the next call.
    [[nodiscard]] std::span<const ClothBounds> TakeBounds();

#pragma endregion

private:
    Shader _shader;

    // The cloths of the last Write().
    GlBuffer _clothBuffer{GlBuffer::Create()};

    // What the shader finds of the boxes: see Bounds in the shader. It stays on the GPU: only the copy of it is read.
    GlBuffer _boundsBuffer{GlBuffer::Create()};

    // The boxes that are awaited, copied from _boundsBuffer. Reading a buffer waits for everything that writes it, so this one is
    // written by nothing else: the GPU may go on with the next calls while the boxes wait here. It is made for reading, so that the
    // driver keeps it in memory of the CPU from the start (a buffer that the shader writes and the CPU reads is moved there by it).
    GlBuffer _readbackBuffer{GlBuffer::Create()};

    // Signalled when the GPU has made the boxes that are awaited. None when none are.
    std::optional<GlFence> _boundsFence{};

    // Whose the boxes that are awaited are.
    std::vector<entt::entity> _awaitedOwners{};

    // Scratch memory, kept from call to call.
    std::vector<uint32_t> _sortableBounds{};

    std::vector<ClothBounds> _bounds{};
};
