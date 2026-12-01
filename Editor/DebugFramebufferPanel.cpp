#include "DebugFramebufferPanel.h"

#include "Camera/CameraFactory.h"
#include "Components/Camera/Camera.h"
#include "Components/Camera/EditorCameraTag.h"
#include "Components/RenderingComponents.h"
#include "EditorTheme.h"
#include "Events/EditorEvents.h"

#include <cmath>

DebugFramebufferPanel::DebugFramebufferPanel(const FramebuffersController* const framebuffersController)
    : _framebuffersController{framebuffersController} {
    IsVisible = false;
}

void DebugFramebufferPanel::Update(entt::registry& registry) {
    if (!IsVisible && _debugViewEntity != entt::null) {
        if (registry.valid(_debugViewEntity)) {
            registry.destroy(_debugViewEntity);
        }
        _debugViewEntity = entt::null;
        _lastFramebufferSize = ImVec2{};
    }
}

void DebugFramebufferPanel::_createDebugCamera(entt::registry& registry) {
    // A camera looking at the scene from outside, rendering into its own framebuffer: the scene meshes first, then
    // the culling debug boxes on top.
    _debugViewEntity = CameraFactory::CreateGameCamera(registry, glm::vec3{0.f, 0.f, 30.f}, 45.f, 1.f, 0.1f, 300.f,
                                                       CameraType::Perspective);

    auto& renderTarget{registry.emplace<RenderTarget>(_debugViewEntity)};
    renderTarget.FramebufferHandle = FramebufferID::FrustumDebugView;
    renderTarget.Viewpoint = _debugViewEntity;
    // Show what the editor camera culls.
    const auto editorCameras{registry.view<Camera, EditorCameraTag>()};
    if (editorCameras.begin() != editorCameras.end()) {
        renderTarget.CullingViewpoint = *editorCameras.begin();
    }

    LayersMask sceneLayers{};
    sceneLayers.Layers.set(static_cast<size_t>(RenderLayer::SceneMeshes));
    renderTarget.Passes.push_back(RenderPass{.ShaderHandle = ShaderID::Standard, .LayersMask = sceneLayers});

    LayersMask debugLayers{};
    debugLayers.Layers.set(static_cast<size_t>(RenderLayer::DebugFrustumIntersections));
    renderTarget.Passes.push_back(RenderPass{.ShaderHandle = ShaderID::FrustumDebug, .LayersMask = debugLayers});
}

void DebugFramebufferPanel::OnRender(entt::dispatcher& dispatcher, entt::registry& registry) {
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
        const ImVec2 framebufferSize{std::round(size.x * scale.x), std::round(size.y * scale.y)};
        if (framebufferSize.x != _lastFramebufferSize.x || framebufferSize.y != _lastFramebufferSize.y) {
            dispatcher.trigger<EditorEvents::ViewportResizedEvent>(
                {FramebufferID::FrustumDebugView, static_cast<int32_t>(framebufferSize.x), static_cast<int32_t>(framebufferSize.y)});
            _lastFramebufferSize = framebufferSize;
        }

        const auto* const framebuffer{_framebuffersController->GetFramebuffer(FramebufferID::FrustumDebugView)};
        ImGui::Image(static_cast<ImTextureID>(framebuffer->GetColorAttachmentID()), size, ImVec2{0.f, 1.f}, ImVec2{1.f, 0.f});

        // Legend.
        auto* const drawList{ImGui::GetWindowDrawList()};
        const ImVec2 legendPosition{position.x + 8.f, position.y + 8.f};
        const float lineHeight{ImGui::GetTextLineHeightWithSpacing()};
        const ImVec2 legendSize{ImGui::CalcTextSize("Outside the editor camera frustum").x + 30.f, lineHeight * 2.f + 8.f};
        drawList->AddRectFilled(legendPosition, ImVec2{legendPosition.x + legendSize.x, legendPosition.y + legendSize.y},
                                ImGui::ColorConvertFloat4ToU32(EditorTheme::Colors::Overlay), 4.f);
        const auto legendLine{[&](const int line, const ImU32 color, const char* const text) {
            const ImVec2 lineStart{legendPosition.x + 8.f, legendPosition.y + 4.f + lineHeight * static_cast<float>(line)};
            const float swatch{ImGui::GetFontSize() * 0.6f};
            const float swatchTop{lineStart.y + (ImGui::GetFontSize() - swatch) * 0.5f};
            drawList->AddRectFilled(ImVec2{lineStart.x, swatchTop}, ImVec2{lineStart.x + swatch, swatchTop + swatch}, color, 2.f);
            drawList->AddText(ImVec2{lineStart.x + swatch + 8.f, lineStart.y}, ImGui::GetColorU32(ImGuiCol_Text), text);
        }};
        legendLine(0, IM_COL32(255, 0, 0, 255), "Inside the editor camera frustum");
        legendLine(1, IM_COL32(0, 255, 0, 255), "Outside the editor camera frustum");
    }

    ImGui::End();
}
