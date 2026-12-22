#pragma once

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <vector>

/**
 * \brief Where the particles of the simulated cloths are drawn in this frame: between the last two steps of the
 *  physics, which writes it anew at every update. The cloths that are effects are in PhysicsEffectsState.
 */
struct ClothShapes {
    /**
     * \brief A cloth, and which particles are its own.
     */
    struct Shape {
        entt::entity Entity{entt::null};

        /**
         * \brief Its first particle, in Positions. The others follow, row after row from the edge at the entity, as
         *  Cloth says.
         */
        uint32_t First{};

        uint32_t Count{};
    };

    std::vector<Shape> Shapes{};

    /**
     * \brief The particles of Shapes, in the world.
     */
    std::vector<glm::vec3> Positions{};
};
