#include "EngineReflection.h"

#include "Components/Physics/Cloth.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/Reflection/Reflection.h"

namespace {

using VE::Reflection::ActionInfo;
using VE::Reflection::ComponentInfo;
using VE::Reflection::FieldInfo;

// Of the choice of the solver, the same for every object made of particles.
constexpr const char* OnGpuTooltip{"Simulated on the GPU, for many particles that the game does not read, as debris or a heap of "
                                   "sand. It then touches the colliders, but not the objects on the CPU"};

// Changes nothing: the replacement that follows is what makes the physics make the cloth again.
void MakeAgain(Cloth&) {}

// With the transform and the box to pick it with, that a cloth needs.
void AddCloth(entt::registry& registry, const entt::entity entity) {
    PhysicsFactory::AddCloth(registry, entity);
}

void RegisterCloth() {
    entt::meta_factory<ClothPins>{}.type("ClothPins").data<ClothPins::Corners>("Corners").data<ClothPins::Edge>("Edge").data<ClothPins::None>("None");

    VE::Reflection::RegisterComponent<Cloth, &AddCloth, &PhysicsFactory::CanAddParticleObject>("Cloth")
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
        .func<&MakeAgain>("MakeAgain")
        .custom<ActionInfo>(ActionInfo{.Label = "Make again", .Tooltip = "At rest where its entity is, as when it was made: for one that is knotted, which nothing unties"});
}

}

namespace VE::Reflection {

void RegisterEngineComponents() {
    RegisterCloth();
}

}
