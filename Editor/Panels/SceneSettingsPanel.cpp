#include "SceneSettingsPanel.h"

#include "Editor/Panels/Inspector.h"
#include "Editor/UI/EditorWidgets.h"

#include "imgui.h"
#include "imgui_internal.h"

void SceneSettingsPanel::OnRender(entt::dispatcher&, entt::registry& registry) {
    // A layout that was saved before this panel was made does not say where it goes: beside the inspector, and behind it.
    if (const auto* const inspector{ImGui::FindWindowByName("Inspector")}) {
        ImGui::SetNextWindowDockID(inspector->DockId, ImGuiCond_FirstUseEver);
    }
    if (ImGui::Begin("Scene Settings", &IsVisible, ImGuiWindowFlags_NoFocusOnAppearing) && !VE::Inspector::DrawSettings(registry)) {
        EditorWidgets::EmptyState("The scene has no settings.");
    }
    ImGui::End();
}
