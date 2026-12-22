#pragma once

#include "Physics/Colliders/TriangleBvh.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"

#include <glm/vec4.hpp>

#include <cstdint>
#include <utility>
#include <vector>

/// @brief The trees of the meshes that particles collide with, one after the other in two buffers of the GPU. None is ever removed.
class GpuTriangleTrees {
public:
    explicit GpuTriangleTrees(GpuDevice& device);

    /// @brief Sends the tree the first time it is asked for.
    /// @param tree It outlives this: it is known by its address.
    /// @return The number of its first node.
    [[nodiscard]] uint32_t FindRoot(const TriangleBvh& tree);

    /// @brief Does nothing when there is no tree.
    void Bind() const;

private:
    GpuDevice& _device;

    // Copies of the buffers: two vec4 for each node, three for each triangle, numbered across all the trees.
    std::vector<glm::vec4> _nodes{};

    std::vector<glm::vec4> _vertices{};

    GpuBuffer _nodeBuffer;

    GpuBuffer _vertexBuffer;

    std::vector<std::pair<const TriangleBvh*, uint32_t>> _roots{};
};
