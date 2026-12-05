#include "GpuColliders.h"

#include "Physics/Colliders/TriangleBvh.h"
#include "Physics/Gpu/GpuParticleShaders.h"

#include <algorithm>
#include <limits>

namespace {

// As the bindings of MeshNodes and MeshVertices in ParticleColliders.glsl.
constexpr GLuint MeshNodeUnit{0};
constexpr GLuint MeshVertexUnit{1};

}

GpuColliders::GpuColliders() {
    glNamedBufferData(_colliderBuffer.GetId(), VE::GpuParticle::PlaceholderBytes, nullptr, GL_DYNAMIC_DRAW);
}

GpuColliders::~GpuColliders() {
    for (const auto texture : {_meshNodeTexture, _meshVertexTexture}) {
        glDeleteTextures(1, &texture);
    }
}

#pragma region Colliders

void GpuColliders::SetPlanes(const std::span<const Plane> planes) {
    _planes.Set(planes);
}

void GpuColliders::MovePlane(const uint32_t plane, const Plane& target) {
    _planes.Move(plane, target);
}

void GpuColliders::SetSolids(const std::span<const Solid> solids) {
    _solids.Set(solids);
}

void GpuColliders::MoveSolid(const uint32_t solid, const Solid& target) {
    _solids.Move(solid, target);
}

void GpuColliders::Translate(const glm::vec3 offset) {
    _planes.Translate(offset);
    _solids.Translate(offset);
}

#pragma endregion

#pragma region Steps

void GpuColliders::BeginStep(const float deltaSeconds) {
    _planes.BeginStep(deltaSeconds);
    _solids.BeginStep(deltaSeconds);
    _upload();
}

void GpuColliders::Advance(const float progress) {
    // Both: each puts its own where they are in this substep.
    const auto havePlanesMoved{_planes.Advance(progress)};
    if (_solids.Advance(progress) || havePlanesMoved) {
        _upload();
    }
}

void GpuColliders::EndStep() {
    _planes.EndStep();
    _solids.EndStep();
}

void GpuColliders::Bind() const {
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, VE::GpuParticle::ColliderBinding, _colliderBuffer.GetId());
    if (_meshNodeTexture != 0) {
        glBindTextureUnit(MeshNodeUnit, _meshNodeTexture);
        glBindTextureUnit(MeshVertexUnit, _meshVertexTexture);
    }
}

#pragma endregion

#pragma region Getters

std::span<const Plane> GpuColliders::GetPlanes() const {
    return _planes.Get();
}

std::span<const Solid> GpuColliders::GetSolids() const {
    return _solids.Get();
}

#pragma endregion

void GpuColliders::_upload() {
    const auto planes{_planes.Get()};
    const auto solids{_solids.Get()};
    if (planes.empty() && solids.empty()) {
        return;
    }
    // The planes and then the solids, as ParticleColliders.glsl reads them.
    const auto speeds{_planes.GetMotions()};
    const auto motions{_solids.GetMotions()};
    _transfer.clear();
    for (auto plane{0uz}; plane < planes.size(); ++plane) {
        _transfer.emplace_back(planes[plane].Normal, planes[plane].Distance);
        _transfer.emplace_back(speeds[plane].Gradient, speeds[plane].Offset);
    }
    for (auto solid{0uz}; solid < solids.size(); ++solid) {
        const auto& [kind, position, rotation, halfSize, shape]{solids[solid]};
        // Its kind as the number the shaders know it by.
        _transfer.emplace_back(position, static_cast<float>(std::to_underlying(kind)));
        _transfer.emplace_back(rotation.x, rotation.y, rotation.z, rotation.w);
        if (kind == SolidKind::Mesh) {
            // Its size and the first node of its tree. A mesh without a shape stops nothing.
            static const TriangleBvh noTriangles{};
            _transfer.emplace_back(halfSize.x, static_cast<float>(_findMeshRoot(shape ? *shape : noTriangles)), 0.f, 0.f);
        } else {
            _transfer.emplace_back(halfSize, 0.f);
        }
        _transfer.emplace_back(motions[solid].Velocity, 0.f);
        _transfer.emplace_back(motions[solid].AngularVelocity, 0.f);
    }
    VE::GpuParticle::Send<glm::vec4>(_colliderBuffer.GetId(), _transfer);
}

uint32_t GpuColliders::_findMeshRoot(const TriangleBvh& shape) {
    if (const auto found{std::ranges::find(_meshRoots, &shape, &std::pair<const TriangleBvh*, uint32_t>::first)}; found != _meshRoots.end()) {
        return found->second;
    }
    // Numbered after the ones already there.
    const auto firstNode{static_cast<uint32_t>(_meshNodes.size() / 2)};
    const auto firstTriangle{static_cast<float>(_meshVertices.size() / 3)};
    for (const auto& node : shape.GetNodes()) {
        const auto isLeaf{node.Count > 0.f};
        _meshNodes.emplace_back(node.Lower, node.First + (isLeaf ? firstTriangle : static_cast<float>(firstNode)));
        _meshNodes.emplace_back(node.Upper, node.Count);
    }
    _meshVertices.append_range(shape.GetVertices());
    // Without triangles: the root is a leaf too far for anything to be near it.
    if (shape.GetNodes().empty()) {
        constexpr glm::vec3 nowhere{std::numeric_limits<float>::max()};
        _meshNodes.emplace_back(nowhere, firstTriangle);
        _meshNodes.emplace_back(nowhere, 1.f);
        _meshVertices.insert(_meshVertices.end(), 3, glm::vec4{0.f});
    }
    if (_meshNodeBuffer.GetId() == 0) {
        _meshNodeBuffer = GlBuffer::Create();
        _meshVertexBuffer = GlBuffer::Create();
        glCreateTextures(GL_TEXTURE_BUFFER, 1, &_meshNodeTexture);
        glCreateTextures(GL_TEXTURE_BUFFER, 1, &_meshVertexTexture);
    }
    VE::GpuParticle::Send<glm::vec4>(_meshNodeBuffer.GetId(), _meshNodes);
    VE::GpuParticle::Send<glm::vec4>(_meshVertexBuffer.GetId(), _meshVertices);
    glTextureBuffer(_meshNodeTexture, GL_RGBA32F, _meshNodeBuffer.GetId());
    glTextureBuffer(_meshVertexTexture, GL_RGBA32F, _meshVertexBuffer.GetId());
    _meshRoots.emplace_back(&shape, firstNode);
    return firstNode;
}
