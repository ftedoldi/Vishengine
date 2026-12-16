#include "TransformReflection.h"

#include "Components/Transforms/RelativeTransform.h"
#include "Coordinates/Transform.h"
#include "Core/Reflection/Reflection.h"
#include "Core/TransformUtils.h"

#include <entt/entt.hpp>

namespace {

// Each goes through TransformUtils, which marks the transform to compute and keeps the hierarchy in step: none comes from
// ComponentOperations, which would change the transform with the registry. No Remove: TransformUtils has no way to take an
// entity out of the hierarchy.
struct TransformOperations {
    static void Add(entt::registry& registry, const entt::entity entity) {
        TransformUtils::AddTransform(registry, entity);
    }

    [[nodiscard]] static bool CanAdd(const entt::registry& registry, const entt::entity entity) {
        return !registry.all_of<RelativeTransform>(entity);
    }

    static void Replace(entt::registry& registry, const entt::entity entity, const RelativeTransform& transform) {
        TransformUtils::SetRelativeTransform(registry, entity, transform.Value);
    }
};

}

namespace VE::Reflection {

void RegisterTransform() {
    // Not a component: the value of RelativeTransform.
    entt::meta_factory<Transform>{}
        .type("Transform")
        .data<&Transform::Position>("Position")
        .data<&Transform::Rotation>("Rotation")
        .data<&Transform::Scale>("Scale");

    // The editor shows it in its own section, which edits the rotation in degrees.
    RegisterComponent<RelativeTransform, TransformOperations>("RelativeTransform")
        .custom<ComponentInfo>(ComponentInfo{.IsHiddenInInspector = true})
        .data<&RelativeTransform::Value>("Value");
}

}
