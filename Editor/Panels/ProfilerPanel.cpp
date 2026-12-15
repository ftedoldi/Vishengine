#include "ProfilerPanel.h"

#include "Editor/UI/EditorTheme.h"
#include "Platform/Profiler.h"
#include "Resources/DisplaySettings.h"

#include "imgui.h"

#include <algorithm>
#include <format>

ProfilerPanel::ProfilerPanel() {
    IsVisible = false;
}

void ProfilerPanel::OnRender(entt::dispatcher&, entt::registry& registry) {
    // Record even when collapsed, so the graph is meaningful as soon as it is shown.
    const float frameMilliseconds{ImGui::GetIO().DeltaTime * 1000.f};
    _frameTimes[_frameTimeOffset] = frameMilliseconds;
    _frameTimeOffset = (_frameTimeOffset + 1) % HistorySize;

    ImGui::SetNextWindowSize(ImVec2{ImGui::GetFontSize() * 30.f, ImGui::GetFontSize() * 26.f}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_FirstUseEver, ImVec2{0.5f, 0.5f});
    if (!ImGui::Begin("Profiler", &IsVisible)) {
        ImGui::End();
        return;
    }

    const auto& io{ImGui::GetIO()};
    ImGui::Text("%.0f FPS", io.Framerate);
    ImGui::SameLine();
    ImGui::TextColored(EditorTheme::Colors::TextMuted, "(%.2f ms per frame)", 1000.f / std::max(io.Framerate, 0.001f));

    // With it the frames are as long as the display wants, and the wait is counted in a scope: see DisplaySettings.
    if (auto* const displaySettings{registry.ctx().find<DisplaySettings>()}) {
        ImGui::SameLine();
        ImGui::Checkbox("VSync", &displaySettings->VSync);
    }

    const float maxFrameTime{*std::ranges::max_element(_frameTimes)};
    const auto overlay{std::format("max {:.2f} ms", maxFrameTime)};
    ImGui::PlotLines("##FrameTimes", _frameTimes.data(), static_cast<int>(HistorySize), static_cast<int>(_frameTimeOffset),
                     overlay.c_str(), 0.f, std::max(maxFrameTime * 1.2f, 1.f),
                     ImVec2{ImGui::GetContentRegionAvail().x, ImGui::GetFontSize() * 4.f});

    ImGui::Spacing();
    constexpr ImGuiTableFlags tableFlags{ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_BordersOuterH |
                                         ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_ScrollY};
    if (ImGui::BeginTable("##ProfilerTable", 3, tableFlags)) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Scope", ImGuiTableColumnFlags_WidthStretch, 2.f);
        ImGui::TableSetupColumn("Average (ms)", ImGuiTableColumnFlags_WidthStretch, 1.f);
        ImGui::TableSetupColumn("Last (ms)", ImGuiTableColumnFlags_WidthStretch, 1.f);
        ImGui::TableHeadersRow();

        ImGui::PushFont(EditorTheme::GetFonts().Mono, 0.f);
        for (const auto& entry : Profiler::GetEntries()) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(entry.Name.c_str());
            ImGui::TableNextColumn();
            ImGui::Text("%8.3f", entry.AverageMilliseconds);
            ImGui::TableNextColumn();
            ImGui::TextColored(EditorTheme::Colors::TextMuted, "%8.3f", entry.LastMilliseconds);
        }
        ImGui::PopFont();
        ImGui::EndTable();
    }

    ImGui::End();
}
