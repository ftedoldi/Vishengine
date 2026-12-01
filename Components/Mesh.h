#pragma once

#include <cstdint>

struct Mesh {
    // If the mesh is an instanced mesh the mesh ID is the same as the ID of the actual mesh.
    uint32_t MeshID{};
};