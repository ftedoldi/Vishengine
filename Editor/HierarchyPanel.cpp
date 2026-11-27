#include "HierarchyPanel.h"

#include "Components/BoundingBox.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/MeshNode.h"
#include "Components/Name.h"
#include "Components/Relationship.h"
#include "Components/SelectedTag.h"
#include "Core/EntityUtils.h"
#include "Core/LightFactory.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Events/GameEvents.h"
#include "imgui.h"

void HierarchyPanel::OnRender(entt::dispatcher& dispatcher, entt::registry& registry) {
    constexpr ImGuiWindowFlags hierarchyFlags{ImGuiWindowFlags_NoCollapse};

    ImGui::Begin("Hierarchy", nullptr, hierarchyFlags);

    _drawMeshes(registry);
    _drawLights(registry);

    // Click on empty space → deselect
    const auto selectedEntitiesView{registry.view<SelectedTag>()};
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left) && ImGui::IsWindowHovered()) {
        for (const auto selectedEntity : selectedEntitiesView) {
            registry.remove<SelectedTag>(selectedEntity);
        }
    }

    // TODO: currently I can only create entities that have no parent (so they don't need any hierarchy information)
    // Once also child entities can be created, this will need to be reviewed as also the relationship components
    // need to be updated.
    if (ImGui::BeginPopupContextWindow("hierarchy_context",
            ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
        if (ImGui::MenuItem("Create Empty Entity")) {
            const auto entity{registry.create()};
            registry.emplace<Name>(entity, "Empty Entity");
            registry.emplace<RelativeTransform>(entity);
            registry.emplace<WorldTransform>(entity);
            registry.emplace<TransformDirtyFlag>(entity);
            registry.emplace<Relationship>(entity);
        }
        if (ImGui::BeginMenu("Create Light")) {
            if (ImGui::MenuItem("Point Light")) {
                const auto entity{registry.create()};
                registry.emplace<Name>(entity, "Point Light");
                registry.emplace<PointLight>(entity);
                registry.emplace<BoundingBox>(entity, Box{glm::vec3{-0.15f}, glm::vec3{0.15f}});
                registry.emplace<RelativeTransform>(entity);
                registry.emplace<WorldTransform>(entity);
                registry.emplace<Relationship>(entity);
                registry.emplace<TransformDirtyFlag>(entity);
            }
            if (ImGui::MenuItem("Directional Light")) {
                const auto entity{registry.create()};
                registry.emplace<Name>(entity, "Directional Light");
                LightFactory::AddDirectionalLight(registry, entity);
            }
            ImGui::EndMenu();
        }
        ImGui::EndPopup();
    }

    ImGui::End();

    if (_entityPendingDeletion != entt::null) {
        EntityUtils::DestroyHierarchy(registry, dispatcher, _entityPendingDeletion);
        _entityPendingDeletion = entt::null;
    }
}

void HierarchyPanel::_drawEntity(entt::registry& registry, const entt::entity entity, const char* displayName) {
    const bool isSelected{registry.any_of<SelectedTag>(entity)};

    ImGuiTreeNodeFlags flags =
        ImGuiTreeNodeFlags_OpenOnArrow |
        ImGuiTreeNodeFlags_SpanAvailWidth |
        ImGuiTreeNodeFlags_Leaf;

    if (isSelected) {
        flags |= ImGuiTreeNodeFlags_Selected;
    }

    const bool opened{ImGui::TreeNodeEx(reinterpret_cast<void*>(static_cast<intptr_t>(entt::to_integral(entity))), flags, "%s", displayName)};
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        registry.get_or_emplace<SelectedTag>(entity);
    }

    if (ImGui::BeginPopupContextItem("entity_deletion_popup")) {
        if (ImGui::Selectable("Delete entity")) {
            _entityPendingDeletion = entity;
        }
        ImGui::EndPopup();
    }

    if (opened) {
        ImGui::TreePop();
    }
}

void HierarchyPanel::_drawMeshes(entt::registry& registry) {
    const auto meshView{registry.view<MeshNode, Relationship, Name>()};
    //ImGui::TextDisabled("%zu object(s)", meshView.size());
    ImGui::Separator();

    for (const auto entity : meshView) {
        const auto& rel{meshView.get<Relationship>(entity)};

        if (rel.Parent == entt::null) {
            _drawEntityNode(entity, registry);
        }
    }
}

void HierarchyPanel::_drawLights(entt::registry& registry) {
    const auto pointLightView{registry.view<PointLight>()};
    ImGui::TextDisabled("%zu object(s)", pointLightView.size());
    ImGui::Separator();

    pointLightView.each([this, &registry](const entt::entity entity, const PointLight&) {
        const auto* name{registry.try_get<Name>(entity)};
        _drawEntity(registry, entity, name ? name->Value.c_str() : "PointLight");
    });

    const auto directionalLightView{registry.view<DirectionalLight>()};
    ImGui::TextDisabled("%zu object(s)", directionalLightView.size());
    ImGui::Separator();

    directionalLightView.each([this, &registry](const entt::entity entity, const DirectionalLight&) {
        const auto* name{registry.try_get<Name>(entity)};
        _drawEntity(registry, entity, name ? name->Value.c_str() : "DirectionalLight");
    });
}

void HierarchyPanel::_drawEntityNode(const entt::entity entity, entt::registry& registry) {
    const auto& name{registry.get<Name>(entity).Value};

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow;

    const bool isOpen{ImGui::TreeNodeEx(reinterpret_cast<void*>(static_cast<intptr_t>(entt::to_integral(entity))), flags, "%s", name.c_str())};

    // Selection and the context menu must work on collapsed nodes too, so they are handled before checking isOpen.
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        registry.get_or_emplace<SelectedTag>(entity);
    }

    if (ImGui::BeginPopupContextItem("entity_deletion_popup")) {
        if (ImGui::Selectable("Delete entity")) {
            _entityPendingDeletion = entity;
        }
        ImGui::EndPopup();
    }

    if (isOpen) {
        // Walk the entity's own children instead of scanning every node for each node of the tree.
        for (const auto child : registry.get<Relationship>(entity).Children) {
            if (registry.all_of<MeshNode, Name>(child)) {
                _drawEntityNode(child, registry);
            }
        }

        ImGui::TreePop();
    }
}
