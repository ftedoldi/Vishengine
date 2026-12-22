#pragma once

#include "Platform/Gpu/GpuBuffer.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <vector>

// Where the particles of the cloths are drawn in this frame: between the last two steps of the physics. Written from scratch by
// PhysicsSystem at every update; read by ClothMeshSystem, which moves the vertices of their meshes there.
// A cloth is in one of the two lists: the ones simulated on the CPU, whose particles are here, and the ones simulated on the GPU,
// whose particles stay there.
struct ClothShapes {
    struct Shape {
        entt::entity Entity{entt::null};

        // Its particles: row after row from the edge at the entity, as Cloth says.
        uint32_t First{};

        uint32_t Count{};
    };

    // The cloths whose particles are in Positions, in the world.
    std::vector<Shape> Shapes{};

    std::vector<glm::vec3> Positions{};

    // The cloths whose particles are in the two buffers of the GPU, relative to GpuOrigin.
    std::vector<Shape> GpuShapes{};

    // Two buffers with a vec4 for each particle, of which xyz is where it is after the last step of the physics, and where it was before
    // it: a particle is drawn GpuAlpha of the way from the second to the first. Null when there are none.
    const GpuBuffer* GpuPositionBuffer{nullptr};

    const GpuBuffer* GpuPreviousPositionBuffer{nullptr};

    float GpuAlpha{1.f};

    // Where the origin of those positions is, in the world.
    glm::vec3 GpuOrigin{0.f};
};
