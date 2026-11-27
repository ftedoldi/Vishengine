#include "InspectorPanel.h"

#include "Components/BoundingBox.h"
#include "Components/Camera/Camera.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Mesh.h"
#include "Components/MeshNode.h"
#include "Components/Name.h"
#include "Components/Projections.h"
#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Components/Transforms/TransformDirtyFlag.h"
#include "Components/Transforms/WorldTransform.h"
#include "Core/LightFactory.h"
#include "EditorSelection.h"
#include "EditorTheme.h"
#include "EditorWidgets.h"

#include "imgui.h"

#include <cmath>
#include <format>
#include <string>

namespace {

using EditorWidgets::Icon;

constexpr glm::vec3 LocalForward{0.f, 0.f, -1.f};

void MarkTransformDirty(entt::registry& registry, const entt::entity entity) {
    registry.emplace_or_replace<TransformDirtyFlag>(entity);
}

bool IsSameRotation(const glm::quat& a, const glm::quat& b) {
    // q and -q are the same rotation.
    return std::abs(glm::dot(a, b)) > 1.f - 1e-6f;
}

}

void InspectorPanel::OnRender(entt::dispatcher&, entt::registry& registry) {
    if (!ImGui::Begin("Inspector", &IsVisible)) {
        ImGui::End();
        return;
    }

    const auto entity{EditorSelection::GetSelected(registry)};
    if (entity == entt::null || !registry.valid(entity)) {
        EditorWidgets::EmptyState("Select an entity in the Hierarchy or in the Scene to inspect its components.");
        ImGui::End();
        return;
    }

    ImGui::PushID(static_cast<int>(entt::to_integral(entity)));
    _drawHeader(entity, registry);
    ImGui::Spacing();

    _drawTransformComponent(entity, registry);
    _drawMeshComponent(entity, registry);
    _drawPointLightComponent(entity, registry);
    _drawDirectionalLightComponent(entity, registry);
    _drawCameraComponent(entity, registry);

    ImGui::Spacing();
    _drawAddComponentButton(entity, registry);
    ImGui::PopID();

    ImGui::End();
}

void InspectorPanel::_drawHeader(const entt::entity entity, entt::registry& registry) {
    auto& name{registry.get_or_emplace<Name>(entity)};

    char buffer[256]{};
    const auto length{std::min(name.Value.size(), sizeof(buffer) - 1)};
    name.Value.copy(buffer, length);

    const float idWidth{ImGui::CalcTextSize("#00000").x + ImGui::GetStyle().ItemSpacing.x};
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - idWidth);
    if (ImGui::InputTextWithHint("##Name", "Entity name", buffer, sizeof(buffer), ImGuiInputTextFlags_AutoSelectAll)) {
        name.Value = buffer;
    }
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(EditorTheme::Colors::TextMuted, "#%u", static_cast<unsigned>(entt::to_integral(entity)));
    ImGui::SetItemTooltip("Entity identifier");
}

void InspectorPanel::_drawTransformComponent(const entt::entity entity, entt::registry& registry) {
    if (!registry.all_of<RelativeTransform>(entity)) {
        return;
    }
    if (!EditorWidgets::BeginComponent("Transform", Icon::Translate, EditorTheme::Colors::Accent)) {
        return;
    }

    auto& transform{registry.get<RelativeTransform>(entity).Value};
    if (EditorWidgets::BeginPropertyTable("TransformProperties")) {
        if (EditorWidgets::Vec3Property("Position", transform.Position, 0.f, 0.05f)) {
            MarkTransformDirty(registry, entity);
        }

        if (_eulerEntity != entity || !IsSameRotation(_eulerRotation, transform.Rotation)) {
            _eulerEntity = entity;
            _eulerRotation = transform.Rotation;
            _eulerDegrees = glm::degrees(glm::eulerAngles(transform.Rotation));
        }
        if (EditorWidgets::Vec3Property("Rotation", _eulerDegrees, 0.f, 0.5f, "%.1f°")) {
            transform.Rotation = glm::normalize(glm::quat{glm::radians(_eulerDegrees)});
            _eulerRotation = transform.Rotation;
            MarkTransformDirty(registry, entity);
        }

        // Transforms only support uniform scale.
        if (EditorWidgets::FloatProperty("Scale", transform.Scale, 0.01f, 0.001f, 1000.f)) {
            MarkTransformDirty(registry, entity);
        }
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TableNextColumn();
        ImGui::TextColored(EditorTheme::Colors::TextMuted, "Relative to the parent");

        EditorWidgets::EndPropertyTable();
    }
    EditorWidgets::EndComponent();
}

void InspectorPanel::_drawMeshComponent(const entt::entity entity, entt::registry& registry) const {
    if (!registry.all_of<MeshNode>(entity)) {
        return;
    }
    if (!EditorWidgets::BeginComponent("Mesh", Icon::Mesh, EditorTheme::Colors::Mesh)) {
        return;
    }

    const auto& meshNode{registry.get<MeshNode>(entity)};
    if (EditorWidgets::BeginPropertyTable("MeshProperties")) {
        EditorWidgets::ReadOnlyProperty("Sub-meshes", std::to_string(meshNode.Meshes.size()).c_str());

        std::string meshIds{};
        for (const auto meshEntity : meshNode.Meshes) {
            if (const auto* const mesh{registry.try_get<Mesh>(meshEntity)}) {
                meshIds += (meshIds.empty() ? "" : ", ") + std::to_string(mesh->MeshID);
            }
        }
        EditorWidgets::ReadOnlyProperty("Mesh IDs", meshIds.empty() ? "-" : meshIds.c_str());
        ImGui::SetItemTooltip("Entities sharing a mesh ID are drawn with GPU instancing");

        if (const auto* const relationship{registry.try_get<Relationship>(entity)}) {
            EditorWidgets::ReadOnlyProperty("Children", std::to_string(relationship->Children.size()).c_str());
        }
        EditorWidgets::EndPropertyTable();
    }
    EditorWidgets::EndComponent();
}

void InspectorPanel::_drawPointLightComponent(const entt::entity entity, entt::registry& registry) const {
    if (!registry.all_of<PointLight>(entity)) {
        return;
    }
    bool removeRequested{false};
    if (EditorWidgets::BeginComponent("Point Light", Icon::PointLight, EditorTheme::Colors::Light, &removeRequested)) {
        auto& light{registry.get<PointLight>(entity)};
        if (EditorWidgets::BeginPropertyTable("PointLightProperties")) {
            EditorWidgets::ColorProperty("Diffuse", light.Diffuse);
            EditorWidgets::ColorProperty("Specular", light.Specular);
            EditorWidgets::ColorProperty("Ambient", light.Ambient);
            EditorWidgets::FloatProperty("Constant", light.Constant, 0.01f, 0.f, 10.f);
            EditorWidgets::FloatProperty("Linear", light.Linear, 0.001f, 0.f, 10.f, "%.4f");
            EditorWidgets::FloatProperty("Quadratic", light.Quadratic, 0.001f, 0.f, 10.f, "%.4f");
            EditorWidgets::EndPropertyTable();
        }
        EditorWidgets::EndComponent();
    }
    if (removeRequested) {
        registry.remove<PointLight>(entity);
    }
}

void InspectorPanel::_drawDirectionalLightComponent(const entt::entity entity, entt::registry& registry) const {
    if (!registry.all_of<DirectionalLight>(entity)) {
        return;
    }
    bool removeRequested{false};
    if (EditorWidgets::BeginComponent("Directional Light", Icon::DirectionalLight, EditorTheme::Colors::Light, &removeRequested)) {
        auto& light{registry.get<DirectionalLight>(entity)};
        if (EditorWidgets::BeginPropertyTable("DirectionalLightProperties")) {
            // The direction is the rotation of the light's local forward, edited as pitch (elevation) and yaw (heading).
            if (auto* const worldTransform{registry.try_get<WorldTransform>(entity)}) {
                auto& rotation{worldTransform->Value.Rotation};
                const glm::vec3 direction{glm::normalize(rotation * LocalForward)};
                float pitch{glm::degrees(std::asin(glm::clamp(direction.y, -1.f, 1.f)))};
                float yaw{glm::degrees(std::atan2(direction.x, -direction.z))};

                bool directionChanged{EditorWidgets::FloatProperty("Pitch", pitch, 0.5f, -89.9f, 89.9f, "%.1f°")};
                ImGui::SetItemTooltip("Elevation of the light direction: -90° points straight down");
                directionChanged |= EditorWidgets::FloatProperty("Yaw", yaw, 0.5f, -180.f, 180.f, "%.1f°");
                if (directionChanged) {
                    const float pitchRadians{glm::radians(pitch)};
                    const float yawRadians{glm::radians(yaw)};
                    const glm::vec3 newDirection{std::cos(pitchRadians) * std::sin(yawRadians),
                                                 std::sin(pitchRadians),
                                                 -std::cos(pitchRadians) * std::cos(yawRadians)};
                    rotation = glm::quatLookAt(newDirection, glm::vec3{0.f, 1.f, 0.f});
                }
            }

            EditorWidgets::ColorProperty("Diffuse", light.Diffuse);
            EditorWidgets::ColorProperty("Specular", light.Specular);
            EditorWidgets::ColorProperty("Ambient", light.Ambient);
            EditorWidgets::EndPropertyTable();
        }

        ImGui::SeparatorText("Shadows");
        if (EditorWidgets::BeginPropertyTable("DirectionalLightShadows")) {
            EditorWidgets::FloatProperty("Distance", light.ShadowDistance, 0.5f, 0.f, 1000.f, "%.1f");
            ImGui::SetItemTooltip("How far behind the camera the shadow viewpoint is placed");
            EditorWidgets::FloatProperty("Half extent", light.ShadowHalfExtent, 0.5f, 1.f, 1000.f, "%.1f");
            ImGui::SetItemTooltip("Half the size of the area covered by the shadow map");
            EditorWidgets::FloatProperty("Near plane", light.ShadowNearPlane, 0.1f, 0.01f, light.ShadowFarPlane - 0.01f, "%.2f");
            EditorWidgets::FloatProperty("Far plane", light.ShadowFarPlane, 0.5f, light.ShadowNearPlane + 0.01f, 5000.f, "%.1f");
            EditorWidgets::EndPropertyTable();
        }
        EditorWidgets::EndComponent();
    }
    if (removeRequested) {
        registry.remove<DirectionalLight>(entity);
    }
}

void InspectorPanel::_drawCameraComponent(const entt::entity entity, entt::registry& registry) const {
    if (!registry.all_of<Camera>(entity)) {
        return;
    }
    if (!EditorWidgets::BeginComponent("Camera", Icon::Camera, EditorTheme::Colors::Camera)) {
        return;
    }

    auto& camera{registry.get<Camera>(entity)};
    if (EditorWidgets::BeginPropertyTable("CameraProperties")) {
        bool projectionChanged{EditorWidgets::FloatProperty("Field of view", camera.FOV, 0.2f, 5.f, 170.f, "%.1f°")};
        projectionChanged |= EditorWidgets::FloatProperty("Near plane", camera.NearPlaneZDistance, 0.01f, 0.001f,
                                                          camera.FarPlaneZDistance - 0.01f, "%.3f");
        projectionChanged |= EditorWidgets::FloatProperty("Far plane", camera.FarPlaneZDistance, 1.f,
                                                          camera.NearPlaneZDistance + 0.01f, 100000.f, "%.1f");
        EditorWidgets::FloatProperty("Move speed", camera.Speed, 0.1f, 0.01f, 1000.f, "%.2f");
        EditorWidgets::EndPropertyTable();

        if (projectionChanged) {
            if (auto* const projection{registry.try_get<Projection>(entity)}) {
                projection->Matrix = camera.GetProjectionMatrix();
            }
        }
    }
    EditorWidgets::EndComponent();
}

void InspectorPanel::_drawAddComponentButton(const entt::entity entity, entt::registry& registry) const {
    const float width{std::min(ImGui::GetContentRegionAvail().x, ImGui::GetFontSize() * 14.f)};
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (ImGui::GetContentRegionAvail().x - width) * 0.5f);
    if (ImGui::Button("Add Component", ImVec2{width, 0.f})) {
        ImGui::OpenPopup("AddComponentMenu");
    }

    if (ImGui::BeginPopup("AddComponentMenu")) {
        bool hasEntries{false};
        if (!registry.all_of<RelativeTransform>(entity)) {
            hasEntries = true;
            if (ImGui::MenuItem("Transform")) {
                registry.emplace<RelativeTransform>(entity);
                static_cast<void>(registry.get_or_emplace<WorldTransform>(entity));
                static_cast<void>(registry.get_or_emplace<Relationship>(entity));
                MarkTransformDirty(registry, entity);
            }
        }
        if (!registry.all_of<PointLight>(entity) && !registry.all_of<DirectionalLight>(entity)) {
            hasEntries = true;
            if (ImGui::MenuItem("Point Light")) {
                auto& light{registry.emplace<PointLight>(entity)};
                light.Diffuse = glm::vec3{1.f};
                light.Specular = glm::vec3{1.f};
                light.Ambient = glm::vec3{0.05f};
                static_cast<void>(registry.get_or_emplace<BoundingBox>(entity, Box{glm::vec3{-0.15f}, glm::vec3{0.15f}}));
                if (!registry.all_of<RelativeTransform>(entity)) {
                    registry.emplace<RelativeTransform>(entity);
                }
                static_cast<void>(registry.get_or_emplace<WorldTransform>(entity));
                static_cast<void>(registry.get_or_emplace<Relationship>(entity));
                MarkTransformDirty(registry, entity);
            }
            if (ImGui::MenuItem("Directional Light")) {
                LightFactory::AddDirectionalLight(registry, entity);
            }
        }
        if (!hasEntries) {
            ImGui::TextDisabled("No other component available");
        }
        ImGui::EndPopup();
    }
}
