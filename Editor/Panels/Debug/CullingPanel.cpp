#include "CullingPanel.h"

#include "Camera/CameraFactory.h"
#include "Components/Camera/Camera.h"
#include "Components/DeadTag.h"
#include "Components/NotSavedTag.h"
#include "Components/RenderingComponents.h"
#include "Coordinates/CoordinateUtils.h"
#include "Coordinates/Transform.h"
#include "Core/TransformUtils.h"
#include "Debug/Components/DebugView.h"
#include "Debug/Rendering/CullingOverlayConstants.h"
#include "Editor/Components/EditorCameraTag.h"
#include "Editor/UI/EditorTheme.h"
#include "Rendering/CullingCounts.h"
#include "Resources/CullingSettings.h"
#include "Resources/ViewportSizes.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <vector>

namespace {

// Where the debug camera is from the editor camera, along its heading: high above and behind it, so that the frustum of the
// editor camera opens from the middle of the image towards its top.
constexpr float DebugCameraHeight{150.f};
constexpr float DebugCameraBehind{110.f};
constexpr float DebugCameraPitchDegrees{-55.f};
// Far enough to see the corners of a forest of 160 meters from there.
constexpr float DebugCameraFarPlane{600.f};

// A line of the legend, with the color it explains if any.
struct LegendLine {
    std::optional<ImU32> Swatch{};
    std::string Text{};
};

ImU32 ToColor(const glm::vec3 color) {
    return ImGui::ColorConvertFloat4ToU32(ImVec4{color.r, color.g, color.b, 1.f});
}

double ToPercent(const uint64_t part, const uint64_t total) {
    return total == 0 ? 0. : 100. * static_cast<double>(part) / static_cast<double>(total);
}

// The colors, then what the culling discarded: counts is null before the first culling.
std::vector<LegendLine> MakeLegend(const CullingCounts* const counts) {
    std::vector<LegendLine> lines{{ToColor(VE::Culling::KeptColor), "Drawn by the editor camera"},
                                  {ToColor(VE::Culling::CulledColor), "Left out: out of its view, or hidden"}};
    if (!counts) {
        return lines;
    }
    const auto discardedTriangles{counts->Triangles - counts->KeptTriangles};
    const auto discardedMeshes{counts->Instances - counts->KeptInstances};
    lines.push_back({});
    lines.push_back({{}, std::format("Triangle draw requests: {}", counts->Triangles)});
    lines.push_back({{}, std::format("Triangles discarded: {}", discardedTriangles)});
    lines.push_back({{}, std::format("Triangles drawn: {}", counts->KeptTriangles)});
    lines.push_back({{}, std::format("Percent of triangles discarded: {:.2f}%", ToPercent(discardedTriangles, counts->Triangles))});
    lines.push_back({});
    lines.push_back({{}, std::format("Mesh draw requests: {}", counts->Instances)});
    lines.push_back({{}, std::format("Meshes discarded: {}", discardedMeshes)});
    lines.push_back({{}, std::format("Meshes drawn: {}", counts->KeptInstances)});
    lines.push_back({{}, std::format("Percent of meshes discarded: {:.2f}%", ToPercent(discardedMeshes, counts->Instances))});
    return lines;
}

// It gives where the legend ends, below it.
ImVec2 DrawLegend(const ImVec2 position, const std::span<const LegendLine> lines) {
    auto* const drawList{ImGui::GetWindowDrawList()};
    const float lineHeight{ImGui::GetTextLineHeightWithSpacing()};
    const float swatch{ImGui::GetFontSize() * 0.6f};
    const float textLeft{swatch + 8.f};
    float textWidth{0.f};
    for (const auto& line : lines) {
        textWidth = std::max(textWidth, ImGui::CalcTextSize(line.Text.c_str()).x);
    }
    const ImVec2 size{textLeft + textWidth + 16.f, lineHeight * static_cast<float>(lines.size()) + 8.f};
    drawList->AddRectFilled(position, ImVec2{position.x + size.x, position.y + size.y}, ImGui::ColorConvertFloat4ToU32(EditorTheme::Colors::Overlay), 4.f);
    for (const auto [index, line] : std::views::enumerate(lines)) {
        const ImVec2 lineStart{position.x + 8.f, position.y + 4.f + lineHeight * static_cast<float>(index)};
        if (line.Swatch) {
            const float swatchTop{lineStart.y + (ImGui::GetFontSize() - swatch) * 0.5f};
            drawList->AddRectFilled(ImVec2{lineStart.x, swatchTop}, ImVec2{lineStart.x + swatch, swatchTop + swatch}, *line.Swatch, 2.f);
        }
        drawList->AddText(ImVec2{lineStart.x + textLeft, lineStart.y}, ImGui::GetColorU32(ImGuiCol_Text), line.Text.c_str());
    }
    return {position.x, position.y + size.y};
}

}

CullingPanel::CullingPanel(const FramebufferStore* const framebuffers, ImageTextures* const textures, const Handle<Framebuffer> viewport)
    : _framebuffers{framebuffers}, _textures{textures}, _viewport{viewport} {
    IsVisible = false;
}

#pragma region Frame

void CullingPanel::OnRender(entt::dispatcher&, entt::registry& registry) {
    if (_viewEntity == entt::null || !registry.valid(_viewEntity)) {
        _createCamera(registry);
    }

    ImGui::SetNextWindowSize(ImVec2{ImGui::GetFontSize() * 32.f, ImGui::GetFontSize() * 24.f}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_FirstUseEver, ImVec2{0.5f, 0.5f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0.f, 0.f});
    const bool isOpen{ImGui::Begin("Culling Debug View", &IsVisible, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)};
    ImGui::PopStyleVar();
    if (!isOpen) {
        ImGui::End();
        return;
    }

    const ImVec2 position{ImGui::GetCursorScreenPos()};
    const ImVec2 size{ImGui::GetContentRegionAvail()};
    if (size.x >= 1.f && size.y >= 1.f) {
        const ImVec2 scale{ImGui::GetIO().DisplayFramebufferScale};
        registry.ctx().emplace<ViewportSizes>().Sizes[_viewport] = {static_cast<int>(std::round(size.x * scale.x)),
                                                                                         static_cast<int>(std::round(size.y * scale.y))};

        const auto* const framebuffer{_framebuffers->Get(_viewport)};
        ImGui::Image(_textures->Get(framebuffer->GetColorImage()), size, ImVec2{0.f, 0.f}, ImVec2{1.f, 1.f});

        const auto legendEnd{DrawLegend(ImVec2{position.x + 8.f, position.y + 8.f}, MakeLegend(registry.ctx().find<const CullingCounts>()))};
        // To compare: the image of the editor is the same without it.
        ImGui::SetCursorScreenPos(ImVec2{legendEnd.x, legendEnd.y + 8.f});
        ImGui::Checkbox("Leave out what is hidden", &registry.ctx().emplace<CullingSettings>().Occlusion);
    }

    ImGui::End();
}

void CullingPanel::Update(entt::registry& registry) {
    if (!IsVisible && _viewEntity != entt::null) {
        if (registry.valid(_viewEntity)) {
            registry.emplace_or_replace<DeadTag>(_viewEntity);
        }
        _viewEntity = entt::null;
    }
}

#pragma endregion

void CullingPanel::_createCamera(entt::registry& registry) {
    const auto editorCameras{registry.view<const Camera, const EditorCameraTag>()};
    const auto editorCamera{editorCameras.begin() != editorCameras.end() ? *editorCameras.begin() : entt::null};

    // Still, above the editor camera as it was when the view opened: the editor camera moves inside a scene that does not.
    const auto editorWorld{editorCamera != entt::null ? TransformUtils::ComputeWorldTransform(registry, editorCamera) : Transform{}};
    const auto yawDegrees{CoordUtils::GetPitchYaw(editorWorld.Rotation).Yaw};
    const auto heading{CoordUtils::MakeRotation({.Pitch = 0.f, .Yaw = yawDegrees}) * glm::vec3{0.f, 0.f, -1.f}};
    const auto position{editorWorld.Position + glm::vec3{0.f, DebugCameraHeight, 0.f} - heading * DebugCameraBehind};

    _viewEntity = CameraFactory::CreateGameCamera(registry, position, {.FovDegrees = 45.f, .NearPlaneZDistance = 0.5f, .FarPlaneZDistance = DebugCameraFarPlane}, 1.f);
    registry.emplace<NotSavedTag>(_viewEntity);
    TransformUtils::SetRelativeTransform(registry, _viewEntity, Transform{position, CoordUtils::MakeRotation({.Pitch = DebugCameraPitchDegrees, .Yaw = yawDegrees})});

    // Rendering into its own framebuffer: the scene meshes first, then over them the colors of what the editor camera culls.
    auto& view{registry.emplace<View>(_viewEntity)};
    view.Output = _viewport;
    view.Viewpoint = _viewEntity;
    view.Layers = RenderLayers::Of({RenderLayer::SceneMeshes, RenderLayer::Culling});
    registry.emplace<DebugView>(_viewEntity, DebugView{.ShownCullingViewpoint = editorCamera});
}
