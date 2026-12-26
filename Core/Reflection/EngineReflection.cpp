#include "EngineReflection.h"

#include "Camera/CameraFactory.h"
#include "Components/Camera/Camera.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/LightCone.h"
#include "Components/Lights/PointLight.h"
#include "Components/ModelNode.h"
#include "Components/Name.h"
#include "Components/Physics/BoxCollider.h"
#include "Components/Physics/CapsuleCollider.h"
#include "Components/Physics/Cloth.h"
#include "Components/Physics/LooseParticles.h"
#include "Components/Physics/MeshCollider.h"
#include "Components/Physics/PhysicsEffectTag.h"
#include "Components/Physics/PlaneCollider.h"
#include "Components/Physics/Rope.h"
#include "Components/Physics/SphereCollider.h"
#include "Core/Factories/LightFactory.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/Reflection/Registration.h"
#include "Core/Reflection/TransformReflection.h"
#include "Resources/FogSettings.h"
#include "Resources/ImageSettings.h"
#include "Resources/PhysicsSettings.h"
#include "Resources/SkySettings.h"

#include <entt/entt.hpp>

#include <concepts>
#include <cstdint>

namespace {

using VE::Reflection::ActionInfo;
using VE::Reflection::ComponentOperations;

constexpr ActionInfo MakeAgainAction{.Label = "Make again", .Tooltip = "At rest where its entity is, as when it was made: for one that is knotted, which nothing unties"};

// Changes nothing: the replacement that follows is what makes the physics make the object again.
template<std::copyable ParticleObject>
void MakeAgain(ParticleObject&) {}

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

// Added, changed and removed by the functions of PhysicsFactory, so that the box to pick the entity with follows.
template<std::copyable Collider, auto AddWithFactory, auto RemoveWithFactory>
    requires std::invocable<decltype(AddWithFactory), entt::registry&, entt::entity, const Collider&> &&
             std::invocable<decltype(RemoveWithFactory), entt::registry&, entt::entity>
struct ShapeOperations : ComponentOperations<Collider> {
    static void Add(entt::registry& registry, const entt::entity entity) {
        AddWithFactory(registry, entity, Collider{});
    }

    static void Replace(entt::registry& registry, const entt::entity entity, const Collider& collider) {
        AddWithFactory(registry, entity, collider);
    }

    static void Remove(entt::registry& registry, const entt::entity entity) {
        RemoveWithFactory(registry, entity);
    }
};

using SphereOperations = ShapeOperations<SphereCollider, &PhysicsFactory::AddSphereCollider, &PhysicsFactory::RemoveSphereCollider>;
using BoxOperations = ShapeOperations<BoxCollider, &PhysicsFactory::AddBoxCollider, &PhysicsFactory::RemoveBoxCollider>;
using CapsuleOperations = ShapeOperations<CapsuleCollider, &PhysicsFactory::AddCapsuleCollider, &PhysicsFactory::RemoveCapsuleCollider>;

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

struct PhysicsEffectOperations : ComponentOperations<PhysicsEffectTag> {
    [[nodiscard]] static bool CanAdd(const entt::registry& registry, const entt::entity entity) {
        return PhysicsFactory::CanAddEffect(registry, entity);
    }
};

// Added by a function of LightFactory, one for each entity.
template<std::copyable Light, auto AddWithFactory>
    requires std::invocable<decltype(AddWithFactory), entt::registry&, entt::entity>
struct LightOperations : ComponentOperations<Light> {
    static void Add(entt::registry& registry, const entt::entity entity) {
        AddWithFactory(registry, entity);
    }

    [[nodiscard]] static bool CanAdd(const entt::registry& registry, const entt::entity entity) {
        return LightFactory::CanAddLight(registry, entity);
    }
};

struct LightConeOperations : ComponentOperations<LightCone> {
    // Alone it does nothing.
    [[nodiscard]] static bool CanAdd(const entt::registry& registry, const entt::entity entity) {
        return registry.all_of<PointLight>(entity) && !registry.all_of<LightCone>(entity);
    }
};

struct CameraOperations : ComponentOperations<Camera> {
    static void Add(entt::registry& registry, const entt::entity entity) {
        CameraFactory::AddCamera(registry, entity);
    }
};

uint32_t CountParticles(const LooseParticles& particles) {
    return particles.Counts.x * particles.Counts.y * particles.Counts.z;
}

void RegisterParticleObjects() {
    VE::Reflection::RegisterComponent<Rope, ParticleObjectOperations<Rope, &PhysicsFactory::AddRope>>()
        .func<&MakeAgain<Rope>>("MakeAgain")
        .custom<ActionInfo>(MakeAgainAction);

    VE::Reflection::RegisterComponent<Cloth, ParticleObjectOperations<Cloth, &PhysicsFactory::AddCloth>>()
        .func<&MakeAgain<Cloth>>("MakeAgain")
        .custom<ActionInfo>(MakeAgainAction);

    VE::Reflection::RegisterComponent<LooseParticles, ParticleObjectOperations<LooseParticles, &PhysicsFactory::AddLooseParticles>>()
        .data<nullptr, &CountParticles>("Total")
        .func<&MakeAgain<LooseParticles>>("MakeAgain")
        .custom<ActionInfo>(MakeAgainAction);

    VE::Reflection::RegisterComponent<PhysicsEffectTag, PhysicsEffectOperations>();
}

void RegisterColliders() {
    VE::Reflection::RegisterComponent<PlaneCollider, PlaneColliderOperations>();
    VE::Reflection::RegisterComponent<SphereCollider, SphereOperations>();
    VE::Reflection::RegisterComponent<BoxCollider, BoxOperations>();
    VE::Reflection::RegisterComponent<CapsuleCollider, CapsuleOperations>();
    VE::Reflection::RegisterComponent<MeshCollider, MeshColliderOperations>();
}

}

namespace VE::Reflection {

void RegisterEngineComponents() {
    RegisterSettings<ImageSettings>();
    RegisterSettings<SkySettings>();
    RegisterSettings<FogSettings>();
    RegisterSettings<PhysicsSettings>();
    RegisterComponent<Name>();
    RegisterTransform();
    RegisterComponent<ModelNode>();
    RegisterParticleObjects();
    RegisterColliders();
    RegisterComponent<PointLight, LightOperations<PointLight, &LightFactory::AddPointLight>>();
    RegisterComponent<LightCone, LightConeOperations>();
    RegisterComponent<DirectionalLight, LightOperations<DirectionalLight, &LightFactory::AddDirectionalLight>>();
    RegisterComponent<Camera, CameraOperations>();
}

}
