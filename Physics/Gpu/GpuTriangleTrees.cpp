#include "GpuTriangleTrees.h"

#include "Physics/Colliders/TriangleBvh.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Platform/Gpu/GpuDevice.h"
#include "Shaders/GlslShaders/Bindings.h"

#include <algorithm>
#include <limits>

GpuTriangleTrees::GpuTriangleTrees(GpuDevice& device) : _device{device}, _nodeBuffer{device, GpuBufferUsage::Storage}, _vertexBuffer{device, GpuBufferUsage::Storage} {}

uint32_t GpuTriangleTrees::FindRoot(const TriangleBvh& tree) {
    if (const auto found{std::ranges::find(_roots, &tree, &std::pair<const TriangleBvh*, uint32_t>::first)}; found != _roots.end()) {
        return found->second;
    }
    // Numbered after the ones already there.
    const auto firstNode{static_cast<uint32_t>(_nodes.size() / 2)};
    const auto triangleCount{_vertices.size() / 3};
    const auto firstTriangle{static_cast<float>(triangleCount)};
    for (const auto& node : tree.GetNodes()) {
        const auto isLeaf{node.Count > 0.f};
        _nodes.emplace_back(node.Lower, node.First + (isLeaf ? firstTriangle : static_cast<float>(firstNode)));
        _nodes.emplace_back(node.Upper, node.Count);
    }
    _vertices.append_range(tree.GetVertices());
    // Without triangles: the root is a leaf too far for anything to be near it.
    if (tree.GetNodes().empty()) {
        constexpr glm::vec3 nowhere{std::numeric_limits<float>::max()};
        _nodes.emplace_back(nowhere, firstTriangle);
        _nodes.emplace_back(nowhere, 1.f);
        _vertices.insert(_vertices.end(), 3, glm::vec4{0.f});
    }
    _nodeBuffer.SetData(_nodes);
    _vertexBuffer.SetData(_vertices);
    _roots.emplace_back(&tree, firstNode);
    return firstNode;
}

void GpuTriangleTrees::Bind() const {
    if (_nodeBuffer.HasStorage()) {
        auto& commands{_device.GetCommands()};
        commands.BindStorageBuffer(VE::Bindings::ParticleMeshNodeBinding, _nodeBuffer);
        commands.BindStorageBuffer(VE::Bindings::ParticleMeshVertexBinding, _vertexBuffer);
    }
}
