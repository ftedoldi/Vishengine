#include "InspectorPanel.h"

#include "Components/BoundingBox.h"
#include "Components/Lights/PointLight.h"
#include "Components/Lights/DirectionalLight.h"

#include "Components/Camera/Camera.h"
#include "Components/MeshNode.h"
#include "Components/Name.h"
#include "Components/SelectedTag.h"
#include "Core/LightFactory.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "imgui.h"

#include <glm/gtc/quaternion.hpp>

namespace {
// Return whether a position was modified.
bool DrawAndUpdateVec3Widget(const char* label, glm::vec3& values) {
    bool isValueModified{};
    ImGui::PushID(label);

    ImGui::Columns(2);
    ImGui::SetColumnWidth(0, 100.f);
    ImGui::Text("%s", label);
    ImGui::NextColumn();

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{0, 0});

    const float lineHeight{ImGui::GetFontSize() + ImGui::GetStyle().FramePadding.y * 2.f};
    const ImVec2 buttonSize{lineHeight + 3.f, lineHeight};
    const float inputWidth{(ImGui::GetContentRegionAvail().x - buttonSize.x * 3.f) / 3.f};

    // X
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{1.f, 0.f, 0.f, 1.f});
    ImGui::BeginDisabled(true);
    ImGui::Button("X", buttonSize);
    ImGui::EndDisabled();
    ImGui::PopStyleColor(1);

    ImGui::SameLine();

    ImGui::SetNextItemWidth(inputWidth);
    ImGuiTextFilter xTextFilter{};
    char xPosition[5];
    std::snprintf(xPosition, sizeof(xPosition), "%.10f", values.x);
    if (ImGui::InputTextWithHint("##XTextFilter", xPosition, xTextFilter.InputBuf, IM_ARRAYSIZE(xTextFilter.InputBuf), ImGuiInputTextFlags_EscapeClearsAll | ImGuiInputTextFlags_EnterReturnsTrue)) {
        xTextFilter.Build();
        values.x = std::stof(xTextFilter.InputBuf);
        isValueModified = true;
    }
    ImGui::SameLine();

    // Y
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{0.f, 1.f, 0.f, 1.f});
    ImGui::BeginDisabled(true);
    ImGui::Button("Y", buttonSize);
    ImGui::EndDisabled();
    ImGui::PopStyleColor(1);

    ImGui::SameLine();

    ImGui::SetNextItemWidth(inputWidth);
    ImGuiTextFilter yTextFilter{};
    char yPosition[5];
    std::snprintf(yPosition, sizeof(yPosition), "%.10f", values.y);
    if (ImGui::InputTextWithHint("##YTextFilter", yPosition, yTextFilter.InputBuf, IM_ARRAYSIZE(yTextFilter.InputBuf), ImGuiInputTextFlags_EscapeClearsAll | ImGuiInputTextFlags_EnterReturnsTrue)) {
        yTextFilter.Build();
        values.y = std::stof(yTextFilter.InputBuf);
        isValueModified = true;
    }
    ImGui::SameLine();

    // Z
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{0.f, 0.f, 1.f, 1.f});
    ImGui::BeginDisabled(true);
    ImGui::Button("Z", buttonSize);
    ImGui::EndDisabled();
    ImGui::PopStyleColor(1);

    ImGui::SameLine();

    ImGui::SetNextItemWidth(inputWidth);
    ImGuiTextFilter zTextFilter{};
    char zPosition[5];
    std::snprintf(zPosition, sizeof(zPosition), "%.10f", values.z);
    if (ImGui::InputTextWithHint("##ZTextFilter", zPosition, zTextFilter.InputBuf, IM_ARRAYSIZE(zTextFilter.InputBuf), ImGuiInputTextFlags_EscapeClearsAll | ImGuiInputTextFlags_EnterReturnsTrue)) {
        zTextFilter.Build();
        values.z = std::stof(zTextFilter.InputBuf);
        isValueModified = true;
    }

    ImGui::PopStyleVar();
    ImGui::Columns(1);
    ImGui::PopID();

    return isValueModified;
}

}

void InspectorPanel::OnRender(entt::dispatcher&, entt::registry& registry) {
    constexpr ImGuiWindowFlags flags{ImGuiWindowFlags_None};

    ImGui::Begin("Inspector", nullptr, flags);
    const auto selectedEntitiesView{registry.view<SelectedTag>()};

    for (const auto selectedEntity : selectedEntitiesView) {
        ImGui::Text("Entity  %u", static_cast<unsigned>(entt::to_integral(selectedEntity)));
        ImGui::Separator();

        _drawMeshComponent(selectedEntity, registry);
        _drawTransformComponent(selectedEntity, registry);
        _drawPointLightComponent(selectedEntity, registry);
        _drawDirectionalLightComponent(selectedEntity, registry);
        _drawCameraComponent(selectedEntity, registry);

        _drawAddComponentMenu(selectedEntity, registry);

        ImGui::Spacing();
        ImGui::Separator();
    }

    ImGui::End();
}

void InspectorPanel::_drawTransformComponent(const entt::entity selectedEntity, entt::registry& registry) const {
    if (!registry.all_of<RelativeTransform>(selectedEntity)) {
        return;
    }

    // TODO: this (along with DrawAndUpdateVec3Widget) is bad and need to be refactored.
    constexpr ImGuiTreeNodeFlags flags{
        ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed |
        ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_AllowOverlap |
        ImGuiTreeNodeFlags_FramePadding};

    if (ImGui::TreeNodeEx("##Transform", flags, "Transform")) {
        // Position
        auto& relativeTransform{registry.get<RelativeTransform>(selectedEntity).Value};
        if (DrawAndUpdateVec3Widget("Position", relativeTransform.Position)) {
            registry.emplace<TransformDirtyFlag>(selectedEntity);
        }

        glm::vec3 euler{glm::degrees(glm::eulerAngles(relativeTransform.Rotation))};
        if (DrawAndUpdateVec3Widget("Rotation", euler)) {
            relativeTransform.Rotation = glm::quat{glm::radians(euler)};
            registry.emplace<TransformDirtyFlag>(selectedEntity);
        }

        ImGui::Columns(2);
        ImGui::SetColumnWidth(0, 100.f);
        ImGui::Text("Scale");
        ImGui::NextColumn();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        if (ImGui::DragFloat("##Scale", &relativeTransform.Scale, 0.01f, 0.001f, 100.f, "%.3f")) {
            registry.emplace<TransformDirtyFlag>(selectedEntity);
        }
        ImGui::Columns(1);

        ImGui::TreePop();
    }
}

void InspectorPanel::_drawMeshComponent(const entt::entity selectedEntity, entt::registry& registry) const {
    if (!registry.any_of<MeshNode>(selectedEntity)) {
        return;
    }

    constexpr ImGuiTreeNodeFlags flags{
        ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed |
        ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_FramePadding};

    if (ImGui::TreeNodeEx("##Mesh", flags, "Mesh")) {
        if (auto* const meshName{registry.try_get<Name>(selectedEntity)}) {
            ImGui::Text("Mesh ID : %s", meshName->Value.c_str());
        }

        ImGui::TreePop();
    }
}

void InspectorPanel::_drawPointLightComponent(const entt::entity selectedEntity, entt::registry& registry) const {
    if (!registry.all_of<PointLight>(selectedEntity)) {
        return;
    }
    constexpr ImGuiTreeNodeFlags flags{
        ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed |
        ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_FramePadding};

    if (ImGui::TreeNodeEx("##PointLight", flags, "Point Light")) {
        auto& pointLight{registry.get<PointLight>(selectedEntity)};
        ImGui::ColorEdit3("Ambient",  &pointLight.Ambient.x);
        ImGui::ColorEdit3("Diffuse",  &pointLight.Diffuse.x);
        ImGui::ColorEdit3("Specular", &pointLight.Specular.x);
        ImGui::TreePop();
    }
}

void InspectorPanel::_drawDirectionalLightComponent(const entt::entity selectedEntity, entt::registry& registry) const {
    if (!registry.all_of<DirectionalLight>(selectedEntity)) {
        return;
    }
    constexpr ImGuiTreeNodeFlags flags{
        ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed |
        ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_FramePadding};

    if (ImGui::TreeNodeEx("##DirectionalLight", flags, "Directional Light")) {
        auto& directionalLight{registry.get<DirectionalLight>(selectedEntity)};

        // The direction is stored as the rotation of the light's local forward (-Z).
        if (auto* const directionalLightWorldTransform{registry.try_get<WorldTransform>(selectedEntity)}) {
            auto& rotation{directionalLightWorldTransform->Value.Rotation};
            glm::vec3 directionalLightDirection{rotation * glm::vec3{0.f, 0.f, -1.f}};

            // Only apply the edit when the user confirmed a value, and never with a zero vector (normalize would yield NaN).
            if (DrawAndUpdateVec3Widget("Direction", directionalLightDirection) &&
                glm::dot(directionalLightDirection, directionalLightDirection) > 1e-6f) {
                directionalLightDirection = glm::normalize(directionalLightDirection);
                const auto up{std::abs(directionalLightDirection.y) > 0.99f ? glm::vec3{0.f, 0.f, 1.f} : glm::vec3{0.f, 1.f, 0.f}};
                rotation = glm::quatLookAt(directionalLightDirection, up);
            }
        }

        ImGui::ColorEdit3("Ambient",  &directionalLight.Ambient.x);
        ImGui::ColorEdit3("Diffuse",  &directionalLight.Diffuse.x);
        ImGui::ColorEdit3("Specular", &directionalLight.Specular.x);

        ImGui::SeparatorText("Shadows");
        ImGui::DragFloat("Distance",    &directionalLight.ShadowDistance,   0.5f, 0.f, 1000.f);
        ImGui::DragFloat("Half extent", &directionalLight.ShadowHalfExtent, 0.5f, 1.f, 1000.f);
        ImGui::DragFloat("Near plane",  &directionalLight.ShadowNearPlane,  0.1f, 0.01f, directionalLight.ShadowFarPlane - 0.01f);
        ImGui::DragFloat("Far plane",   &directionalLight.ShadowFarPlane,   0.5f, directionalLight.ShadowNearPlane + 0.01f, 5000.f);
        ImGui::TreePop();
    }
}

void InspectorPanel::_drawCameraComponent(const entt::entity selectedEntity, entt::registry& registry) const {
    if (!registry.all_of<Camera>(selectedEntity)) {
        return;
    }

    constexpr ImGuiTreeNodeFlags flags{
        ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed |
        ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_FramePadding};

    if (ImGui::TreeNodeEx("##Camera", flags, "Camera")) {
        ImGui::Text("Camera");
        ImGui::TreePop();
    }
}

void InspectorPanel::_drawAddComponentMenu(const entt::entity selectedEntity, entt::registry& registry) const {
    ImGui::Spacing();
    if (ImGui::Button("Add Component", ImVec2{ImGui::GetContentRegionAvail().x, 0.f})) {
        ImGui::OpenPopup("add_component_popup");
    }
    if (ImGui::BeginPopup("add_component_popup")) {
        if (!registry.all_of<RelativeTransform>(selectedEntity)) {
            if (ImGui::Selectable("Transform")) {
                registry.emplace<RelativeTransform>(selectedEntity);
                registry.get_or_emplace<WorldTransform>(selectedEntity);
                registry.get_or_emplace<TransformDirtyFlag>(selectedEntity);
            }
        }
        if (!registry.all_of<PointLight>(selectedEntity)) {
            if (ImGui::Selectable("Point Light")) {
                registry.emplace<PointLight>(selectedEntity);
                registry.get_or_emplace<BoundingBox>(selectedEntity, Box{glm::vec3{-0.15f}, glm::vec3{0.15f}});
            }
        }
        if (!registry.all_of<DirectionalLight>(selectedEntity)) {
            if (ImGui::Selectable("Directional Light")) {
                LightFactory::AddDirectionalLight(registry, selectedEntity);
            }
        }
        ImGui::EndPopup();
    }
}

