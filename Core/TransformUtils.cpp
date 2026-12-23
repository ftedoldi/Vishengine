#include "TransformUtils.h"

#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"

#include <vector>

namespace {

// Null for an entity out of the hierarchy, and for one without a parent.
entt::entity GetParent(const entt::registry& registry, const entt::entity entity) {
    const auto* const relationship{registry.try_get<const Relationship>(entity)};
    return relationship && registry.valid(relationship->Parent) ? relationship->Parent : entt::entity{entt::null};
}

bool IsUnder(const entt::registry& registry, entt::entity entity, const entt::entity ancestor) {
    while (entity != entt::null && entity != ancestor) {
        entity = GetParent(registry, entity);
    }
    return entity == ancestor;
}

}

namespace TransformUtils {

void AddTransform(entt::registry& registry, const entt::entity entity, const Transform& relativeTransform, const entt::entity parent) {
    if (!registry.all_of<RelativeTransform>(entity)) {
        registry.emplace<RelativeTransform>(entity, relativeTransform);
    }
    static_cast<void>(registry.get_or_emplace<WorldTransform>(entity));
    if (!registry.all_of<Relationship>(entity)) {
        registry.emplace<Relationship>(entity).Parent = parent;
        if (parent != entt::null) {
            registry.patch<Relationship>(parent, [entity](Relationship& relationship) { relationship.Children.push_back(entity); });
        }
    }
    registry.emplace_or_replace<TransformDirtyFlag>(entity);
}

bool SetParent(entt::registry& registry, const entt::entity entity, const entt::entity parent) {
    if (parent != entt::null && IsUnder(registry, parent, entity)) {
        return false;
    }
    AddTransform(registry, entity);
    if (parent != entt::null && !registry.all_of<Relationship>(parent)) {
        AddTransform(registry, parent);
    }
    const auto oldParent{GetParent(registry, entity)};
    // It keeps its place among the children.
    if (oldParent == parent) {
        return true;
    }
    if (oldParent != entt::null) {
        registry.patch<Relationship>(oldParent, [entity](Relationship& relationship) { std::erase(relationship.Children, entity); });
    }
    if (parent != entt::null) {
        registry.patch<Relationship>(parent, [entity](Relationship& relationship) { relationship.Children.push_back(entity); });
    }
    registry.patch<Relationship>(entity, [parent](Relationship& relationship) { relationship.Parent = parent; });
    return true;
}

void SetRelativeTransform(entt::registry& registry, const entt::entity entity, const Transform& relativeTransform) {
    registry.get<RelativeTransform>(entity).Value = relativeTransform;
    registry.emplace_or_replace<TransformDirtyFlag>(entity);
}

#pragma region World transforms

Transform ComputeWorldTransform(const entt::registry& registry, const entt::entity entity) {
    auto worldTransform{registry.get<const RelativeTransform>(entity).Value};
    const auto* relationship{registry.try_get<const Relationship>(entity)};
    while (relationship && registry.valid(relationship->Parent)) {
        const auto* const parentTransform{registry.try_get<const RelativeTransform>(relationship->Parent)};
        if (!parentTransform) {
            break;
        }
        worldTransform = parentTransform->Value.Cumulate(worldTransform);
        relationship = registry.try_get<const Relationship>(relationship->Parent);
    }
    return worldTransform;
}

void SetWorldTransform(entt::registry& registry, const entt::entity entity, const Transform& worldTransform) {
    const auto* const relationship{registry.try_get<Relationship>(entity)};
    if (relationship && registry.valid(relationship->Parent)) {
        if (const auto* const parentTransform{registry.try_get<WorldTransform>(relationship->Parent)}) {
            SetRelativeTransform(registry, entity, parentTransform->Value.Invert().Cumulate(worldTransform));
            return;
        }
    }
    SetRelativeTransform(registry, entity, worldTransform);
}

#pragma endregion

}
