#include "InspectorPanel.h"

#include "Components/Camera/Camera.h"
#include "Editor/Components/FlySpeed.h"
#include "Components/Lights/DirectionalLight.h"
#include "Components/Lights/PointLight.h"
#include "Components/Mesh.h"
#include "Components/MeshNode.h"
#include "Components/Name.h"
#include "Components/Physics/MeshCollider.h"
#include "Components/Physics/PlaneCollider.h"
#include "Components/Relationship.h"
#include "Components/Transforms/RelativeTransform.h"
#include "Coordinates/CoordinateUtils.h"
#include "Core/Factories/LightFactory.h"
#include "Core/Factories/PhysicsFactory.h"
#include "Core/TransformUtils.h"
#include "Math/Math.h"
#include "Editor/EditorSelection.h"
#include "Editor/UI/EditorTheme.h"
#include "Editor/UI/EditorWidgets.h"
#include "Inspector.h"

#include "imgui.h"

#include <array>
#include <cmath>
#include <format>
#include <string>

namespace {

using EditorWidgets::Icon;

bool IsSameRotation(const glm::quat a, const glm::quat b) {
    // q and -q are the same rotation. The dot product is the cosine of half the angle between the two, which near 1
    // changes with the square of the angle: with the default tolerance a turn of half a degree would be missed.
    constexpr float tolerance{1.e-6f};
    return Math::IsNearlyEqual(std::abs(glm::dot(a, b)), 1.f, tolerance);
}

void DrawHeader(const entt::entity entity, entt::registry& registry) {
    auto& name{registry.get_or_emplace<Name>(entity)};

    std::array<char, 256> buffer{};
    const auto length{std::min(name.Value.size(), buffer.size() - 1)};
    name.Value.copy(buffer.data(), length);

    const float idWidth{ImGui::CalcTextSize("#00000").x + ImGui::GetStyle().ItemSpacing.x};
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - idWidth);
    if (ImGui::InputTextWithHint("##Name", "Entity name", buffer.data(), buffer.size(), ImGuiInputTextFlags_AutoSelectAll)) {
        registry.patch<Name>(entity, [&buffer](Name& editedName) { editedName.Value = buffer.data(); });
    }
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(EditorTheme::Colors::TextMuted, "#%u", static_cast<unsigned>(entt::to_integral(entity)));
    ImGui::SetItemTooltip("Entity identifier");
}

void DrawMeshComponent(const entt::entity entity, entt::registry& registry) {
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
            if (const auto* const mesh{registry.valid(meshEntity) ? registry.try_get<Mesh>(meshEntity) : nullptr}) {
                meshIds += (meshIds.empty() ? "" : ", ") + std::to_string(mesh->Value.Index);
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

void DrawPointLightComponent(const entt::entity entity, entt::registry& registry) {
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

void DrawDirectionalLightComponent(const entt::entity entity, entt::registry& registry) {
    if (!registry.all_of<DirectionalLight>(entity)) {
        return;
    }
    bool removeRequested{false};
    if (EditorWidgets::BeginComponent("Directional Light", Icon::DirectionalLight, EditorTheme::Colors::Light, &removeRequested)) {
        auto& light{registry.get<DirectionalLight>(entity)};
        if (EditorWidgets::BeginPropertyTable("DirectionalLightProperties")) {
            // The direction is the one of the local forward. As the rest of the transform, it is relative to the parent.
            if (const auto* const relativeTransform{registry.try_get<const RelativeTransform>(entity)}) {
                auto [pitch, yaw]{CoordUtils::GetPitchYaw(relativeTransform->Value.Rotation)};
                bool directionChanged{EditorWidgets::FloatProperty("Pitch", pitch, 0.5f, -89.9f, 89.9f, "%.1f°")};
                ImGui::SetItemTooltip("Elevation of the light direction: -90° points straight down");
                directionChanged |= EditorWidgets::FloatProperty("Yaw", yaw, 0.5f, -180.f, 180.f, "%.1f°");
                if (directionChanged) {
                    auto transform{relativeTransform->Value};
                    transform.Rotation = CoordUtils::MakeRotation({pitch, yaw});
                    TransformUtils::SetRelativeTransform(registry, entity, transform);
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

void DrawCameraComponent(const entt::entity entity, entt::registry& registry) {
    if (!registry.all_of<Camera>(entity)) {
        return;
    }
    if (!EditorWidgets::BeginComponent("Camera", Icon::Camera, EditorTheme::Colors::Camera)) {
        return;
    }

    auto& camera{registry.get<Camera>(entity)};
    if (EditorWidgets::BeginPropertyTable("CameraProperties")) {
        // The projection follows, see CameraProjectionSystem.
        EditorWidgets::FloatProperty("Field of view", camera.FovDegrees, 0.2f, 5.f, 170.f, "%.1f°");
        EditorWidgets::FloatProperty("Near plane", camera.NearPlaneZDistance, 0.01f, 0.001f, camera.FarPlaneZDistance - 0.01f, "%.3f");
        EditorWidgets::FloatProperty("Far plane", camera.FarPlaneZDistance, 1.f, camera.NearPlaneZDistance + 0.01f, 100000.f, "%.1f");
        if (auto* const flySpeed{registry.try_get<FlySpeed>(entity)}) {
            EditorWidgets::FloatProperty("Move speed", flySpeed->Value, 0.1f, 0.01f, 1000.f, "%.2f");
        }
        EditorWidgets::EndPropertyTable();
    }
    EditorWidgets::EndComponent();
}

// The planes, the spheres and the boxes that stop the particles: read by the physics at every frame.
void DrawColliderComponents(const entt::entity entity, entt::registry& registry) {
    if (registry.all_of<PlaneCollider>(entity)) {
        bool removeRequested{false};
        if (EditorWidgets::BeginComponent("Plane Collider", Icon::Entity, EditorTheme::Colors::Physics, &removeRequested)) {
            ImGui::TextColored(EditorTheme::Colors::TextMuted, "Through its entity: the particles stay on the side of its Y axis.");
            EditorWidgets::EndComponent();
        }
        if (removeRequested) {
            registry.remove<PlaneCollider>(entity);
        }
    }
    if (registry.all_of<SphereCollider>(entity)) {
        bool removeRequested{false};
        if (EditorWidgets::BeginComponent("Sphere Collider", Icon::Entity, EditorTheme::Colors::Physics, &removeRequested)) {
            auto& sphere{registry.get<SphereCollider>(entity)};
            if (EditorWidgets::BeginPropertyTable("SphereColliderProperties")) {
                EditorWidgets::FloatProperty("Radius", sphere.Radius, 0.01f, 0.001f, 1000.f, "%.3f");
                ImGui::SetItemTooltip("In the space of its entity: as large as its scale makes it");
                EditorWidgets::EndPropertyTable();
            }
            EditorWidgets::EndComponent();
        }
        if (removeRequested) {
            registry.remove<SphereCollider>(entity);
        }
    }
    if (registry.all_of<BoxCollider>(entity)) {
        bool removeRequested{false};
        if (EditorWidgets::BeginComponent("Box Collider", Icon::Entity, EditorTheme::Colors::Physics, &removeRequested)) {
            auto& box{registry.get<BoxCollider>(entity)};
            if (EditorWidgets::BeginPropertyTable("BoxColliderProperties")) {
                if (EditorWidgets::Vec3Property("Half size", box.HalfSize, 0.5f, 0.01f)) {
                    box.HalfSize = glm::max(box.HalfSize, glm::vec3{0.001f});
                }
                ImGui::SetItemTooltip("In the space of its entity: as large as its scale makes it");
                EditorWidgets::EndPropertyTable();
            }
            EditorWidgets::EndComponent();
        }
        if (removeRequested) {
            registry.remove<BoxCollider>(entity);
        }
    }
    if (registry.all_of<MeshCollider>(entity)) {
        bool removeRequested{false};
        if (EditorWidgets::BeginComponent("Mesh Collider", Icon::Mesh, EditorTheme::Colors::Physics, &removeRequested)) {
            ImGui::PushTextWrapPos(0.f);
            ImGui::TextColored(EditorTheme::Colors::TextMuted,
                               "The triangles of its meshes, each with two sides: the particles stay on the side they come from. Nothing is inside.");
            ImGui::PopTextWrapPos();
            EditorWidgets::EndComponent();
        }
        if (removeRequested) {
            registry.remove<MeshCollider>(entity);
        }
    }
    if (registry.all_of<CapsuleCollider>(entity)) {
        bool removeRequested{false};
        if (EditorWidgets::BeginComponent("Capsule Collider", Icon::Entity, EditorTheme::Colors::Physics, &removeRequested)) {
            auto& capsule{registry.get<CapsuleCollider>(entity)};
            if (EditorWidgets::BeginPropertyTable("CapsuleColliderProperties")) {
                EditorWidgets::FloatProperty("Radius", capsule.Radius, 0.01f, 0.001f, 1000.f, "%.3f");
                EditorWidgets::FloatProperty("Half height", capsule.HalfHeight, 0.01f, 0.f, 1000.f, "%.3f");
                ImGui::SetItemTooltip("Half the length of its axis, along the Y of its entity, between the centers of its round ends");
                EditorWidgets::EndPropertyTable();
            }
            EditorWidgets::EndComponent();
        }
        if (removeRequested) {
            registry.remove<CapsuleCollider>(entity);
        }
    }
}

void DrawAddComponentButton(const entt::entity entity, entt::registry& registry) {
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
                TransformUtils::AddTransform(registry, entity);
            }
        }
        if (!registry.all_of<PointLight>(entity) && !registry.all_of<DirectionalLight>(entity)) {
            hasEntries = true;
            if (ImGui::MenuItem("Point Light")) {
                LightFactory::AddPointLight(registry, entity);
            }
            if (ImGui::MenuItem("Directional Light")) {
                LightFactory::AddDirectionalLight(registry, entity);
            }
        }
        if (!registry.all_of<PlaneCollider>(entity)) {
            hasEntries = true;
            if (ImGui::MenuItem("Plane Collider")) {
                PhysicsFactory::AddPlaneCollider(registry, entity);
            }
        }
        if (!registry.all_of<SphereCollider>(entity)) {
            hasEntries = true;
            if (ImGui::MenuItem("Sphere Collider")) {
                PhysicsFactory::AddSphereCollider(registry, entity);
            }
        }
        if (!registry.all_of<BoxCollider>(entity)) {
            hasEntries = true;
            if (ImGui::MenuItem("Box Collider")) {
                PhysicsFactory::AddBoxCollider(registry, entity);
            }
        }
        if (!registry.all_of<CapsuleCollider>(entity)) {
            hasEntries = true;
            if (ImGui::MenuItem("Capsule Collider")) {
                PhysicsFactory::AddCapsuleCollider(registry, entity);
            }
        }
        // Of the meshes it has.
        if (registry.all_of<MeshNode>(entity) && !registry.all_of<MeshCollider>(entity)) {
            hasEntries = true;
            if (ImGui::MenuItem("Mesh Collider")) {
                PhysicsFactory::AddMeshCollider(registry, entity);
            }
        }
        hasEntries |= VE::Inspector::DrawAddMenuItems(registry, entity);
        if (!hasEntries) {
            ImGui::TextDisabled("No other component available");
        }
        ImGui::EndPopup();
    }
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
    DrawHeader(entity, registry);
    ImGui::Spacing();

    _drawTransformComponent(entity, registry);
    DrawMeshComponent(entity, registry);
    DrawPointLightComponent(entity, registry);
    DrawDirectionalLightComponent(entity, registry);
    DrawCameraComponent(entity, registry);
    DrawColliderComponents(entity, registry);
    VE::Inspector::DrawComponents(registry, entity);

    ImGui::Spacing();
    DrawAddComponentButton(entity, registry);
    ImGui::PopID();

    ImGui::End();
}

void InspectorPanel::_drawTransformComponent(const entt::entity entity, entt::registry& registry) {
    if (!registry.all_of<RelativeTransform>(entity)) {
        return;
    }
    if (!EditorWidgets::BeginComponent("Transform", Icon::Translate, EditorTheme::Colors::Accent)) {
        return;
    }

    auto transform{registry.get<const RelativeTransform>(entity).Value};
    bool changed{false};
    if (EditorWidgets::BeginPropertyTable("TransformProperties")) {
        changed |= EditorWidgets::Vec3Property("Position", transform.Position, 0.f, 0.05f);

        if (_eulerEntity != entity || !IsSameRotation(_eulerRotation, transform.Rotation)) {
            _eulerEntity = entity;
            _eulerRotation = transform.Rotation;
            _eulerDegrees = glm::degrees(glm::eulerAngles(transform.Rotation));
        }
        if (EditorWidgets::Vec3Property("Rotation", _eulerDegrees, 0.f, 0.5f, "%.1f°")) {
            transform.Rotation = glm::normalize(glm::quat{glm::radians(_eulerDegrees)});
            _eulerRotation = transform.Rotation;
            changed = true;
        }

        // Transforms only support uniform scale.
        changed |= EditorWidgets::FloatProperty("Scale", transform.Scale, 0.01f, 0.001f, 1000.f);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TableNextColumn();
        ImGui::TextColored(EditorTheme::Colors::TextMuted, "Relative to the parent");

        EditorWidgets::EndPropertyTable();
    }
    EditorWidgets::EndComponent();
    if (changed) {
        TransformUtils::SetRelativeTransform(registry, entity, transform);
    }
}

