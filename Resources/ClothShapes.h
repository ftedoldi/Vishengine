#pragma once

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <vector>

// Where the particles of the cloths are drawn in this frame, in the world: between the last two steps of the physics. Written from
// scratch by PhysicsSystem at every update; read by ClothMeshSystem, which moves the vertices of their meshes there.
struct ClothShapes {
    struct Shape {
        entt::entity Entity{entt::null};

        // Its particles in Positions: row after row from the edge at the entity, as Cloth says.
        uint32_t First{};

        uint32_t Count{};
    };

    std::vector<Shape> Shapes{};

    std::vector<glm::vec3> Positions{};
};
