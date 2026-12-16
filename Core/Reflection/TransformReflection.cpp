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
    RegisterFields<Transform>();
    RegisterComponent<RelativeTransform, TransformOperations>();
}

}
