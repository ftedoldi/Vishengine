#include "TransformReflection.h"

#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Coordinates/Transform.h"
#include "Core/Log.h"
#include "Core/Reflection/Registration.h"
#include "Core/TransformUtils.h"

#include <entt/entt.hpp>

namespace {

// The two go through TransformUtils, which marks the transform to compute and keeps the two sides of the hierarchy in step: nothing
// comes from ComponentOperations, which would change them with the registry. No Remove: nothing takes an entity out of the hierarchy.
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

struct RelationshipOperations {
    static void Add(entt::registry& registry, const entt::entity entity) {
        TransformUtils::AddTransform(registry, entity);
    }

    [[nodiscard]] static bool CanAdd(const entt::registry& registry, const entt::entity entity) {
        return !registry.all_of<Relationship>(entity);
    }

    static void Replace(entt::registry& registry, const entt::entity entity, const Relationship& relationship) {
        if (!TransformUtils::SetParent(registry, entity, relationship.Parent)) {
            Log::Warning("An entity cannot be under itself in the hierarchy: its parent stays the one it was");
        }
    }
};

}

namespace VE::Reflection {

void RegisterTransform() {
    // Not a component: the value of RelativeTransform.
    RegisterFields<Transform>();
    RegisterComponent<RelativeTransform, TransformOperations>();
    RegisterComponent<Relationship, RelationshipOperations>();
}

}
