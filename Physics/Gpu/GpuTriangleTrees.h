#pragma once

#include "Physics/Colliders/TriangleBvh.h"
#include "Platform/Gpu/GpuBuffer.h"
#include "Platform/Gpu/GpuDevice.h"

#include <glm/vec4.hpp>

#include <cstdint>
#include <utility>
#include <vector>

/**
 * \brief The triangles of the meshes that particles collide with, on the GPU. A mesh that was sent there stays until
 *  this is destroyed.
 */
class GpuTriangleTrees {
public:
    /**
     * \brief Makes it without meshes.
     * \param device The GPU device. It outlives the trees.
     */
    explicit GpuTriangleTrees(GpuDevice& device);

    /**
     * \brief Finds where the tree of a mesh is on the GPU, and sends it there the first time.
     * \param tree The tree. It outlives this, and stays at the same address.
     * \return The number of its first node, counted across all the trees.
     */
    [[nodiscard]] uint32_t FindRoot(const TriangleBvh& tree);

    /**
     * \brief Lets the shaders find the trees. It does nothing when there are none.
     */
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
