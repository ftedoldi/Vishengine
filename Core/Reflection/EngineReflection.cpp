#include "EngineReflection.h"

#include "Components/Lights/PointLight.h"
#include "Components/Name.h"
#include "Components/Physics/BoxCollider.h"
#include "Components/Physics/CapsuleCollider.h"
#include "Components/Physics/Cloth.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/MeshCollider.h"
#include "Components/Physics/PlaneCollider.h"
#include "Components/Physics/Rope.h"
#include "Components/Physics/SphereCollider.h"
#include "Core/Factories/LightFactory.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/Reflection/Reflection.h"
#include "Core/Reflection/TransformReflection.h"

#include <concepts>
#include <cstdint>

namespace {

using VE::Reflection::ActionInfo;
using VE::Reflection::ComponentInfo;
using VE::Reflection::ComponentOperations;
using VE::Reflection::FieldInfo;

// Of the choice of the solver, the same for every object made of particles.
constexpr const char* OnGpuTooltip{"Simulated on the GPU, for many particles that the game does not read, as debris or a heap of "
                                   "sand. It then touches the colliders, but not the objects on the CPU"};

constexpr ActionInfo MakeAgainAction{.Label = "Make again", .Tooltip = "At rest where its entity is, as when it was made: for one that is knotted, which nothing unties"};

// Changes nothing: the replacement that follows is what makes the physics make the object again.
template<std::copyable ParticleObject>
void MakeAgain(ParticleObject&) {}

// What every entity of a scene has, which the editor shows in its own way: the name in the header of the inspector.
void RegisterName() {
    VE::Reflection::RegisterComponent<Name>("Name")
        .custom<ComponentInfo>(ComponentInfo{.IsHiddenInInspector = true})
        .data<&Name::Value>("Value");
}

// Added by a function of PhysicsFactory, with the transform and the box to pick them with that they need, one for each
// entity.
template<std::copyable ParticleObject, auto AddWithFactory>
    requires std::invocable<decltype(AddWithFactory), entt::registry&, entt::entity, const ParticleObject&>
struct ParticleObjectOperations : ComponentOperations<ParticleObject> {
    static void Add(entt::registry& registry, const entt::entity entity) {
        AddWithFactory(registry, entity, ParticleObject{});
    }

    [[nodiscard]] static bool CanAdd(const entt::registry& registry, const entt::entity entity) {
        return PhysicsFactory::CanAddParticleObject(registry, entity);
    }
};

// Added by a function of PhysicsFactory, with their transform and a box as large as they are to pick them with.
template<std::copyable Collider, auto AddWithFactory>
    requires std::invocable<decltype(AddWithFactory), entt::registry&, entt::entity, const Collider&>
struct ColliderOperations : ComponentOperations<Collider> {
    static void Add(entt::registry& registry, const entt::entity entity) {
        AddWithFactory(registry, entity, Collider{});
    }
};

struct PlaneColliderOperations : ComponentOperations<PlaneCollider> {
    static void Add(entt::registry& registry, const entt::entity entity) {
        PhysicsFactory::AddPlaneCollider(registry, entity);
    }
};

struct MeshColliderOperations : ComponentOperations<MeshCollider> {
    static void Add(entt::registry& registry, const entt::entity entity) {
        PhysicsFactory::AddMeshCollider(registry, entity);
    }

    [[nodiscard]] static bool CanAdd(const entt::registry& registry, const entt::entity entity) {
        return PhysicsFactory::CanAddMeshCollider(registry, entity);
    }
};

struct PointLightOperations : ComponentOperations<PointLight> {
    static void Add(entt::registry& registry, const entt::entity entity) {
        LightFactory::AddPointLight(registry, entity);
    }

    [[nodiscard]] static bool CanAdd(const entt::registry& registry, const entt::entity entity) {
        return LightFactory::CanAddLight(registry, entity);
    }
};

// Of the sizes of the colliders, which are in the space of their entity.
constexpr const char* EntitySpaceTooltip{"In the space of its entity: as large as its scale makes it"};

void RegisterColliders() {
    VE::Reflection::RegisterComponent<PlaneCollider, PlaneColliderOperations>("PlaneCollider")
        .custom<ComponentInfo>(ComponentInfo{.Label = "Plane Collider", .Category = VE::Reflection::ComponentCategory::Physics, .Description = "Through its entity: the particles stay on the side of its Y axis."});

    VE::Reflection::RegisterComponent<SphereCollider, ColliderOperations<SphereCollider, &PhysicsFactory::AddSphereCollider>>("SphereCollider")
        .custom<ComponentInfo>(ComponentInfo{.Label = "Sphere Collider", .Category = VE::Reflection::ComponentCategory::Physics})
        .data<&SphereCollider::Radius>("Radius")
        .custom<FieldInfo>(FieldInfo{.Tooltip = EntitySpaceTooltip, .Speed = 0.01f, .Min = 0.001f, .Max = 1000.f});

    VE::Reflection::RegisterComponent<BoxCollider, ColliderOperations<BoxCollider, &PhysicsFactory::AddBoxCollider>>("BoxCollider")
        .custom<ComponentInfo>(ComponentInfo{.Label = "Box Collider", .Category = VE::Reflection::ComponentCategory::Physics})
        .data<&BoxCollider::HalfSize>("HalfSize")
        .custom<FieldInfo>(FieldInfo{.Label = "Half size", .Tooltip = EntitySpaceTooltip, .Speed = 0.01f, .Min = 0.001f, .Max = 1000.f});

    VE::Reflection::RegisterComponent<CapsuleCollider, ColliderOperations<CapsuleCollider, &PhysicsFactory::AddCapsuleCollider>>("CapsuleCollider")
        .custom<ComponentInfo>(ComponentInfo{.Label = "Capsule Collider", .Category = VE::Reflection::ComponentCategory::Physics})
        .data<&CapsuleCollider::Radius>("Radius")
        .custom<FieldInfo>(FieldInfo{.Tooltip = EntitySpaceTooltip, .Speed = 0.01f, .Min = 0.001f, .Max = 1000.f})
        .data<&CapsuleCollider::HalfHeight>("HalfHeight")
        .custom<FieldInfo>(FieldInfo{.Label = "Half height", .Tooltip = "Half the length of its axis, along the Y of its entity, between the centers of its round ends", .Speed = 0.01f, .Min = 0.f, .Max = 1000.f});

    VE::Reflection::RegisterComponent<MeshCollider, MeshColliderOperations>("MeshCollider")
        .custom<ComponentInfo>(ComponentInfo{.Label = "Mesh Collider", .Category = VE::Reflection::ComponentCategory::Physics, .Description = "The triangles of its meshes, each with two sides: the particles stay on the side they come from. Nothing is inside."});
}

void RegisterPointLight() {
    VE::Reflection::RegisterComponent<PointLight, PointLightOperations>("PointLight")
        .custom<ComponentInfo>(ComponentInfo{.Label = "Point Light", .Category = VE::Reflection::ComponentCategory::Light})
        .data<&PointLight::Diffuse>("Diffuse")
        .custom<FieldInfo>(FieldInfo{.IsColor = true})
        .data<&PointLight::Specular>("Specular")
        .custom<FieldInfo>(FieldInfo{.IsColor = true})
        .data<&PointLight::Ambient>("Ambient")
        .custom<FieldInfo>(FieldInfo{.IsColor = true})
        .data<&PointLight::Constant>("Constant")
        .custom<FieldInfo>(FieldInfo{.Speed = 0.01f, .Min = 0.f, .Max = 10.f})
        .data<&PointLight::Linear>("Linear")
        .custom<FieldInfo>(FieldInfo{.Speed = 0.001f, .Min = 0.f, .Max = 10.f, .Format = "%.4f"})
        .data<&PointLight::Quadratic>("Quadratic")
        .custom<FieldInfo>(FieldInfo{.Speed = 0.001f, .Min = 0.f, .Max = 10.f, .Format = "%.4f"});
}

uint32_t CountParticles(const LooseParticles& particles) {
    return particles.Counts.x * particles.Counts.y * particles.Counts.z;
}

void RegisterRope() {
    VE::Reflection::RegisterComponent<Rope, ParticleObjectOperations<Rope, &PhysicsFactory::AddRope>>("Rope")
        .custom<ComponentInfo>(ComponentInfo{.Category = VE::Reflection::ComponentCategory::Physics})
        .data<&Rope::Length>("Length")
        .custom<FieldInfo>(FieldInfo{.Speed = 0.01f, .Min = 0.01f, .Max = 1000.f, .Format = "%.2f m"})
        .data<&Rope::Segments>("Segments")
        .custom<FieldInfo>(FieldInfo{.Min = 1.f, .Max = 2000.f})
        .data<&Rope::Mass>("Mass")
        .custom<FieldInfo>(FieldInfo{.Speed = 0.01f, .Min = 0.001f, .Max = 10000.f, .Format = "%.3f kg"})
        .data<&Rope::Compliance>("Compliance")
        .custom<FieldInfo>(FieldInfo{.Tooltip = "How much each segment stretches: 0 does not", .Speed = 0.0001f, .Min = 0.f, .Max = 100.f, .Format = "%.4f m/N"})
        .data<&Rope::Radius>("Radius")
        .custom<FieldInfo>(FieldInfo{.Tooltip = "Half its thickness. 0: it goes through everything", .Speed = 0.001f, .Min = 0.f, .Max = 10.f, .Format = "%.3f m"})
        .data<&Rope::CollidesWithItself>("CollidesWithItself")
        .custom<FieldInfo>(FieldInfo{.Label = "Collides with itself", .Tooltip = "Kept out of itself where it coils: it is then as thick as its segments are long there, and no faster than a fifth of a segment in a substep"})
        .data<&Rope::IsOnGpu>("IsOnGpu")
        .custom<FieldInfo>(FieldInfo{.Label = "On the GPU", .Tooltip = OnGpuTooltip})
        .func<&MakeAgain<Rope>>("MakeAgain")
        .custom<ActionInfo>(MakeAgainAction);
}

void RegisterLooseParticles() {
    VE::Reflection::RegisterComponent<LooseParticles, ParticleObjectOperations<LooseParticles, &PhysicsFactory::AddLooseParticles>>("LooseParticles")
        .custom<ComponentInfo>(ComponentInfo{.Label = "Loose Particles", .Category = VE::Reflection::ComponentCategory::Physics})
        .data<&LooseParticles::Counts>("Counts")
        .custom<FieldInfo>(FieldInfo{.Label = "Particles along", .Tooltip = "The X, Y and Z axes of its entity", .Min = 1.f, .Max = 200.f})
        .data<nullptr, &CountParticles>("Total")
        .data<&LooseParticles::Radius>("Radius")
        .custom<FieldInfo>(FieldInfo{.Tooltip = "Of each particle", .Speed = 0.001f, .Min = 0.001f, .Max = 10.f, .Format = "%.3f m"})
        .data<&LooseParticles::Mass>("Mass")
        .custom<FieldInfo>(FieldInfo{.Label = "Mass of each", .Speed = 0.001f, .Min = 0.0001f, .Max = 10000.f, .Format = "%.4f kg"})
        .data<&LooseParticles::IsOnGpu>("IsOnGpu")
        .custom<FieldInfo>(FieldInfo{.Label = "On the GPU", .Tooltip = OnGpuTooltip})
        .func<&MakeAgain<LooseParticles>>("MakeAgain")
        .custom<ActionInfo>(MakeAgainAction);
}

void RegisterCloth() {
    entt::meta_factory<ClothPins>{}.type("ClothPins").data<ClothPins::Corners>("Corners").data<ClothPins::Edge>("Edge").data<ClothPins::None>("None");

    VE::Reflection::RegisterComponent<Cloth, ParticleObjectOperations<Cloth, &PhysicsFactory::AddCloth>>("Cloth")
        .custom<ComponentInfo>(ComponentInfo{.Category = VE::Reflection::ComponentCategory::Physics})
        .data<&Cloth::Size>("Size")
        .custom<FieldInfo>(FieldInfo{.Tooltip = "Of the edge at its entity, along X, and from that edge, along Z", .Speed = 0.01f, .Min = 0.01f, .Max = 1000.f, .Format = "%.2f m", .Axes = "XZ"})
        .data<&Cloth::Segments>("Segments")
        .custom<FieldInfo>(FieldInfo{.Label = "Squares", .Tooltip = "Along X and along Z", .Min = 1.f, .Max = 500.f, .Axes = "XZ"})
        .data<&Cloth::Mass>("Mass")
        .custom<FieldInfo>(FieldInfo{.Speed = 0.01f, .Min = 0.001f, .Max = 10000.f, .Format = "%.3f kg"})
        .data<&Cloth::Pins>("Pins")
        .custom<FieldInfo>(FieldInfo{.Tooltip = "What its entity holds: the two ends of the edge, all of it, or nothing"})
        .data<&Cloth::Radius>("Radius")
        .custom<FieldInfo>(FieldInfo{.Tooltip = "Half its thickness. 0: it goes through everything", .Speed = 0.001f, .Min = 0.f, .Max = 10.f, .Format = "%.3f m"})
        .data<&Cloth::CollidesWithItself>("CollidesWithItself")
        .custom<FieldInfo>(FieldInfo{.Label = "Collides with itself", .Tooltip = "Kept out of itself where it folds: it is then as thick as its squares there, and no faster than a fifth of a square in a substep"})
        .data<&Cloth::IsOnGpu>("IsOnGpu")
        .custom<FieldInfo>(FieldInfo{.Label = "On the GPU", .Tooltip = OnGpuTooltip})
        .data<&Cloth::StretchCompliance>("StretchCompliance")
        .custom<FieldInfo>(FieldInfo{.Label = "Stretch", .Tooltip = "Of the sides of the squares: 0 does not stretch", .Speed = 0.0001f, .Min = 0.f, .Max = 100.f, .Format = "%.4f m/N", .Group = "Compliance"})
        .data<&Cloth::ShearCompliance>("ShearCompliance")
        .custom<FieldInfo>(FieldInfo{.Label = "Shear", .Tooltip = "Of the diagonals of the squares: how easily a square becomes a rhombus", .Speed = 0.0001f, .Min = 0.f, .Max = 100.f, .Format = "%.4f m/N", .Group = "Compliance"})
        .data<&Cloth::BendCompliance>("BendCompliance")
        .custom<FieldInfo>(FieldInfo{.Label = "Bend", .Tooltip = "How easily it folds", .Speed = 0.01f, .Min = 0.f, .Max = 1000.f, .Format = "%.2f m/N", .Group = "Compliance"})
        .func<&MakeAgain<Cloth>>("MakeAgain")
        .custom<ActionInfo>(MakeAgainAction);
}

}

namespace VE::Reflection {

void RegisterEngineComponents() {
    RegisterName();
    RegisterTransform();
    RegisterRope();
    RegisterCloth();
    RegisterLooseParticles();
    RegisterColliders();
    RegisterPointLight();
}

}
