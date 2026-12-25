#include "GpuColliders.h"

#include "Physics/Colliders/TriangleBvh.h"
#include "Platform/Gpu/GpuCommands.h"
#include "Shaders/GlslShaders/Common/Bindings.h"
#include "Shaders/GlslShaders/Particles/ColliderConstants.h"

#include <cassert>
#include <type_traits>
#include <variant>

namespace {

// As ParticleColliders.glsl reads the kinds and their sizes.
static_assert(std::is_same_v<std::variant_alternative_t<VE::Collider::SphereKind, SolidShape>, SolidSphere> &&
              std::is_same_v<std::variant_alternative_t<VE::Collider::BoxKind, SolidShape>, SolidBox> &&
              std::is_same_v<std::variant_alternative_t<VE::Collider::CapsuleKind, SolidShape>, SolidCapsule> &&
              std::is_same_v<std::variant_alternative_t<VE::Collider::MeshKind, SolidShape>, SolidMesh>);

// A function for each kind, for std::visit.
template<typename... Visits>
struct Overloaded : Visits... {
    using Visits::operator()...;
};

}

GpuColliders::GpuColliders(GpuDevice& device)
    : _device{device}, _meshTrees{device}, _buffer{device, GpuBufferUsage::Storage} {}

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
    _device.GetCommands().BindStorageBuffer(VE::Bindings::ParticleColliderBinding, _buffer);
    _meshTrees.Bind();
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
    const auto planeVelocities{_planes.GetVelocities()};
    const auto solidVelocities{_solids.GetVelocities()};
    _transfer.clear();
    for (auto plane{0uz}; plane < planes.size(); ++plane) {
        _transfer.emplace_back(planes[plane].Normal, planes[plane].Distance);
        _transfer.emplace_back(planeVelocities[plane].Gradient, planeVelocities[plane].Offset);
    }
    for (auto solid{0uz}; solid < solids.size(); ++solid) {
        const auto& rotation{solids[solid].Rotation};
        // Its kind as the number the shaders know it by.
        _transfer.emplace_back(solids[solid].Position, static_cast<float>(solids[solid].Shape.index()));
        _transfer.emplace_back(rotation.x, rotation.y, rotation.z, rotation.w);
        _transfer.push_back(_packSizes(solids[solid]));
        _transfer.emplace_back(solidVelocities[solid].Linear, 0.f);
        _transfer.emplace_back(solidVelocities[solid].Angular, 0.f);
    }
    assert(_transfer.size() == VE::Collider::PlaneSize * planes.size() + VE::Collider::SolidSize * solids.size());
    _buffer.SetData(_transfer);
}

glm::vec4 GpuColliders::_packSizes(const Solid& solid) {
    return std::visit(Overloaded{[](const SolidSphere& sphere) { return glm::vec4{sphere.Radius, 0.f, 0.f, 0.f}; },
                                 [](const SolidBox& box) { return glm::vec4{box.HalfExtents, 0.f}; },
                                 [](const SolidCapsule& capsule) { return glm::vec4{capsule.Radius, capsule.HalfHeight, 0.f, 0.f}; },
                                 [this](const SolidMesh& mesh) {
                                     // A mesh without triangles stops nothing.
                                     static constexpr TriangleBvh noTriangles{};
                                     const auto root{_meshTrees.FindRoot(mesh.Triangles ? *mesh.Triangles : noTriangles)};
                                     return glm::vec4{mesh.Scale, static_cast<float>(root)};
                                 }},
                      solid.Shape);
}
