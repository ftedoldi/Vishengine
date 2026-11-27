#include "ProfilerPanel.h"

#include "Platform/Profiler.h"

#include "imgui.h"

ProfilerPanel::ProfilerPanel() {
    IsVisible = false;
}

void ProfilerPanel::OnRender(entt::dispatcher&, entt::registry&) {
    ImGui::Begin("Profiler", &IsVisible);

    ImGui::Text("%.1f FPS (%.2f ms)", ImGui::GetIO().Framerate, 1000.f / ImGui::GetIO().Framerate);
    ImGui::Separator();

    constexpr ImGuiTableFlags tableFlags{ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchProp};
    if (ImGui::BeginTable("##ProfilerTable", 3, tableFlags)) {
        ImGui::TableSetupColumn("Scope");
        ImGui::TableSetupColumn("Average (ms)");
        ImGui::TableSetupColumn("Last (ms)");
        ImGui::TableHeadersRow();

        for (const auto& entry : Profiler::GetEntries()) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(entry.Name.c_str());
            ImGui::TableNextColumn();
            ImGui::Text("%.3f", entry.AverageMilliseconds);
            ImGui::TableNextColumn();
            ImGui::Text("%.3f", entry.LastMilliseconds);
        }
        ImGui::EndTable();
    }

    ImGui::End();
}
