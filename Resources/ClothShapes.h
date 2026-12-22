#pragma once

#include "Platform/Gpu/GpuBuffer.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <vector>

/**
 * \brief Where the particles of the cloths are drawn in this frame: between the last two steps of the physics, which
 *  writes it anew at every update. A cloth is in one of the two lists.
 */
struct ClothShapes {
    /**
     * \brief A cloth, and which particles are its own.
     */
    struct Shape {
        entt::entity Entity{entt::null};

        /**
         * \brief Its first particle, in Positions or in the buffers of the GPU. The others follow, row after row from
         *  the edge at the entity, as Cloth says.
         */
        uint32_t First{};

        uint32_t Count{};
    };

    /**
     * \brief The cloths simulated on the CPU, whose particles are in Positions.
     */
    std::vector<Shape> Shapes{};

    /**
     * \brief The particles of Shapes, in the world.
     */
    std::vector<glm::vec3> Positions{};

    /**
     * \brief The cloths simulated on the GPU, whose particles are in the two buffers below, relative to GpuOrigin.
     */
    std::vector<Shape> GpuShapes{};

    /**
     * \brief A vec4 for each particle, of which xyz is where it is after the last step of the physics. Null when the
     *  physics has no solver on the GPU.
     */
    const GpuBuffer* GpuPositionBuffer{nullptr};

    /**
     * \brief A vec4 for each particle, of which xyz is where it was before the last step of the physics. Null when the
     *  physics has no solver on the GPU.
     */
    const GpuBuffer* GpuPreviousPositionBuffer{nullptr};

    /**
     * \brief How far from where it was to where it is a particle of the GPU is drawn, from 0 to 1.
     */
    float GpuAlpha{1.f};

    /**
     * \brief Where the origin of the positions in the buffers of the GPU is, in the world.
     */
    glm::vec3 GpuOrigin{0.f};
};
