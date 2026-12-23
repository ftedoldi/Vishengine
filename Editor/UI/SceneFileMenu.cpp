#include "SceneFileMenu.h"

#include "Core/Log.h"
#include "Core/Serialization/SceneFile.h"
#include "Editor/EditorEvents.h"
#include "Editor/Resources/OpenScene.h"
#include "Editor/Resources/SceneBeforePlay.h"
#include "Editor/UI/EditorTheme.h"
#include "Platform/Paths.h"

#include "imgui.h"

#include <string>
#include <system_error>

namespace {

constexpr const char* NamePopup{"Save Scene As"};

// Empty when the scene has no file yet.
std::filesystem::path GetScenePath(const entt::registry& registry) {
    const auto* const openScene{registry.ctx().find<const OpenScene>()};
    return openScene ? openScene->Path : std::filesystem::path{};
}

bool IsPlayed(const entt::registry& registry) {
    const auto* const sceneBeforePlay{registry.ctx().find<const SceneBeforePlay>()};
    return sceneBeforePlay && sceneBeforePlay->Copy;
}

}

SceneFileMenu::SceneFileMenu(const std::filesystem::path& assetsRoot) : _scenesDirectory{assetsRoot / "Scenes"} {}

void SceneFileMenu::DrawItems(entt::dispatcher& dispatcher, const entt::registry& registry) {
    ImGui::BeginDisabled(IsPlayed(registry));
    if (ImGui::MenuItem("Save Scene", "Ctrl+S")) {
        _save(dispatcher, registry);
    }
    if (ImGui::MenuItem("Save Scene As...")) {
        _askForTheName(registry);
    }
    ImGui::EndDisabled();
}

void SceneFileMenu::Update(entt::dispatcher& dispatcher, const entt::registry& registry) {
    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_S, ImGuiInputFlags_RouteGlobal)) {
        if (IsPlayed(registry)) {
            Log::Warning("The scene is not saved while it is played: stop the simulation first");
        } else {
            _save(dispatcher, registry);
        }
    }
    if (_openNamePopup) {
        ImGui::OpenPopup(NamePopup);
        _openNamePopup = false;
    }
    const ImGuiViewport* const viewport{ImGui::GetMainViewport()};
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2{0.5f, 0.5f});
    if (ImGui::BeginPopupModal(NamePopup, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
        _drawNamePopup(dispatcher);
        ImGui::EndPopup();
    }
}

void SceneFileMenu::_save(entt::dispatcher& dispatcher, const entt::registry& registry) {
    if (const auto path{GetScenePath(registry)}; !path.empty()) {
        dispatcher.enqueue<EditorEvents::SaveSceneRequestedEvent>({path});
    } else {
        _askForTheName(registry);
    }
}

void SceneFileMenu::_askForTheName(const entt::registry& registry) {
    const auto name{Paths::ToUtf8(GetScenePath(registry).stem())};
    _name.fill('\0');
    name.copy(_name.data(), _name.size() - 1);
    // Opened out of the menu, whose identifiers are not the ones of the window.
    _openNamePopup = true;
}

void SceneFileMenu::_drawNamePopup(entt::dispatcher& dispatcher) {
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 20.f);
    const bool isEntered{ImGui::InputTextWithHint("##Name", "Name of the scene", _name.data(), _name.size(), ImGuiInputTextFlags_EnterReturnsTrue)};

    auto path{_scenesDirectory / Paths::FromUtf8(_name.data())};
    path += VE::Serialization::SceneExtension;
    std::error_code error{};
    if (std::filesystem::exists(path, error)) {
        ImGui::TextColored(EditorTheme::Colors::Warning, "It takes the place of the scene that has this name");
    } else {
        ImGui::TextColored(EditorTheme::Colors::TextMuted, "In the folder Scenes of the assets");
    }

    const bool hasName{_name[0] != '\0'};
    ImGui::BeginDisabled(!hasName);
    const bool isConfirmed{ImGui::Button("Save", ImVec2{ImGui::GetFontSize() * 8.f, 0.f})};
    ImGui::EndDisabled();
    ImGui::SameLine();
    if ((isConfirmed || isEntered) && hasName) {
        dispatcher.enqueue<EditorEvents::SaveSceneRequestedEvent>({path});
        ImGui::CloseCurrentPopup();
    }
    if (ImGui::Button("Cancel", ImVec2{ImGui::GetFontSize() * 8.f, 0.f}) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        ImGui::CloseCurrentPopup();
    }
}
