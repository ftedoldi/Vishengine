#include "DebugFramebufferPanel.h"

#include "Camera/CameraFactory.h"
#include "Components/Camera/Camera.h"
#include "Editor/Components/EditorCameraTag.h"
#include "Components/DeadTag.h"
#include "Components/RenderingComponents.h"
#include "EditorTheme.h"
#include "RenderingComponents/CullingOverlayConstants.h"
#include "Resources/ViewportSizes.h"

#include <cmath>

namespace {

ImU32 ToColor(const glm::vec3 color) {
    return ImGui::ColorConvertFloat4ToU32(ImVec4{color.r, color.g, color.b, 1.f});
}

}

DebugFramebufferPanel::DebugFramebufferPanel(const FramebufferStore* const framebuffers, const Handle<Framebuffer> viewport)
    : _framebuffers{framebuffers}, _viewport{viewport} {
    IsVisible = false;
}

#pragma region Frame

void DebugFramebufferPanel::OnRender(entt::dispatcher&, entt::registry& registry) {
    if (_debugViewEntity == entt::null || !registry.valid(_debugViewEntity)) {
        _createDebugCamera(registry);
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
        ImGui::Image(static_cast<ImTextureID>(framebuffer->GetColorAttachmentID()), size, ImVec2{0.f, 1.f}, ImVec2{1.f, 0.f});

        // Legend.
        auto* const drawList{ImGui::GetWindowDrawList()};
        const ImVec2 legendPosition{position.x + 8.f, position.y + 8.f};
        const float lineHeight{ImGui::GetTextLineHeightWithSpacing()};
        const ImVec2 legendSize{ImGui::CalcTextSize("Culled by the editor camera").x + 30.f, lineHeight * 2.f + 8.f};
        drawList->AddRectFilled(legendPosition, ImVec2{legendPosition.x + legendSize.x, legendPosition.y + legendSize.y},
                                ImGui::ColorConvertFloat4ToU32(EditorTheme::Colors::Overlay), 4.f);
        const auto legendLine{[&](const int line, const ImU32 color, const char* const text) {
            const ImVec2 lineStart{legendPosition.x + 8.f, legendPosition.y + 4.f + lineHeight * static_cast<float>(line)};
            const float swatch{ImGui::GetFontSize() * 0.6f};
            const float swatchTop{lineStart.y + (ImGui::GetFontSize() - swatch) * 0.5f};
            drawList->AddRectFilled(ImVec2{lineStart.x, swatchTop}, ImVec2{lineStart.x + swatch, swatchTop + swatch}, color, 2.f);
            drawList->AddText(ImVec2{lineStart.x + swatch + 8.f, lineStart.y}, ImGui::GetColorU32(ImGuiCol_Text), text);
        }};
        legendLine(0, ToColor(VE::Culling::KeptColor), "Drawn by the editor camera");
        legendLine(1, ToColor(VE::Culling::CulledColor), "Culled by the editor camera");
    }

    ImGui::End();
}

void DebugFramebufferPanel::Update(entt::registry& registry) {
    if (!IsVisible && _debugViewEntity != entt::null) {
        if (registry.valid(_debugViewEntity)) {
            registry.emplace_or_replace<DeadTag>(_debugViewEntity);
        }
        _debugViewEntity = entt::null;
    }
}

#pragma endregion

void DebugFramebufferPanel::_createDebugCamera(entt::registry& registry) {
    // A camera looking at the scene from outside, rendering into its own framebuffer: the scene meshes first, then
    // over them the colors of what the editor camera culls.
    _debugViewEntity = CameraFactory::CreateGameCamera(registry, glm::vec3{0.f, 0.f, 30.f}, {.FovDegrees = 45.f, .NearPlaneZDistance = 0.1f, .FarPlaneZDistance = 300.f}, 1.f);

    auto& renderTarget{registry.emplace<RenderTarget>(_debugViewEntity)};
    renderTarget.Output = _viewport;
    renderTarget.Viewpoint = _debugViewEntity;
    // Show what the editor camera culls.
    const auto editorCameras{registry.view<const Camera, const EditorCameraTag>()};
    if (editorCameras.begin() != editorCameras.end()) {
        renderTarget.ShownCullingViewpoint = *editorCameras.begin();
    }

    renderTarget.Layers = RenderLayers::Of({RenderLayer::SceneMeshes, RenderLayer::DebugFrustumIntersections});
}
