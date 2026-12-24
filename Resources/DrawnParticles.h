#pragma once

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <vector>

/**
 * \brief Where the particles of the simulated objects are drawn in this frame: between the last two steps of the
 *  physics, which writes it anew at every update. The objects that are effects are in PhysicsEffectsState.
 */
struct DrawnParticles {
    /**
     * \brief A rope, a cloth or loose particles, and which particles are its own.
     */
    struct Object {
        entt::entity Entity{entt::null};

        /**
         * \brief Its first particle, in Positions. The others follow, in the order that its description says.
         */
        uint32_t First{};

        uint32_t Count{};
    };

    std::vector<Object> Objects{};

    /**
     * \brief The particles of Objects, in the world.
     */
    std::vector<glm::vec3> Positions{};
};
