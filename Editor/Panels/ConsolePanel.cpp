#include "ConsolePanel.h"

#include "Core/Log.h"
#include "Editor/UI/EditorTheme.h"
#include "Editor/UI/EditorWidgets.h"

#include "imgui.h"

#include <format>
#include <string>
#include <vector>

namespace {

const ImVec4& LevelColor(const LogLevel level) {
    switch (level) {
        case LogLevel::Warning: return EditorTheme::Colors::Warning;
        case LogLevel::Error:   return EditorTheme::Colors::Error;
        case LogLevel::Info:    break;
    }
    return EditorTheme::Colors::Info;
}

EditorWidgets::Icon LevelIcon(const LogLevel level) {
    switch (level) {
        case LogLevel::Warning: return EditorWidgets::Icon::Warning;
        case LogLevel::Error:   return EditorWidgets::Icon::Error;
        case LogLevel::Info:    break;
    }
    return EditorWidgets::Icon::Info;
}

std::string FormatTimestamp(const double seconds) {
    const auto totalMilliseconds{static_cast<long long>(seconds * 1000.0)};
    const auto minutes{totalMilliseconds / 60'000};
    const auto secondsPart{(totalMilliseconds / 1000) % 60};
    const auto milliseconds{totalMilliseconds % 1000};
    return std::format("{:02}:{:02}.{:03}", minutes, secondsPart, milliseconds);
}

// A toggle showing a severity icon and its message count.
bool SeverityToggle(const char* const id, const EditorWidgets::Icon icon, const ImVec4 color, const uint32_t count,
                    bool& enabled, const char* const tooltip) {
    const auto label{std::format("{}##{}", count, id)};
    const float iconSize{ImGui::GetTextLineHeight()};
    const ImVec2 textSize{ImGui::CalcTextSize(label.c_str(), nullptr, true)};
    const ImVec2 padding{ImGui::GetStyle().FramePadding};
    const ImVec2 size{padding.x * 2.f + iconSize + ImGui::GetStyle().ItemInnerSpacing.x + textSize.x, ImGui::GetFrameHeight()};

    const ImVec2 position{ImGui::GetCursorScreenPos()};
    const bool pressed{ImGui::InvisibleButton(id, size)};
    if (pressed) {
        enabled = !enabled;
    }

    auto* const drawList{ImGui::GetWindowDrawList()};
    const bool hovered{ImGui::IsItemHovered()};
    const ImU32 background{enabled ? ImGui::GetColorU32(hovered ? ImGuiCol_ButtonHovered : ImGuiCol_Button)
                                   : (hovered ? ImGui::GetColorU32(ImGuiCol_FrameBg) : 0u)};
    if (background != 0u) {
        drawList->AddRectFilled(position, ImVec2{position.x + size.x, position.y + size.y}, background, ImGui::GetStyle().FrameRounding);
    }

    const ImVec4 tint{enabled ? color : EditorTheme::Colors::TextMuted};
    EditorWidgets::DrawIcon(drawList, icon, ImVec2{position.x + padding.x + iconSize * 0.5f, position.y + size.y * 0.5f},
                            iconSize * 0.85f, EditorWidgets::ToU32(tint));
    drawList->AddText(ImVec2{position.x + padding.x + iconSize + ImGui::GetStyle().ItemInnerSpacing.x, position.y + padding.y},
                      ImGui::GetColorU32(enabled ? ImGuiCol_Text : ImGuiCol_TextDisabled), label.c_str(),
                      label.c_str() + label.find("##"));
    ImGui::SetItemTooltip("%s", tooltip);
    return pressed;
}

}

void ConsolePanel::OnRender(entt::dispatcher&, entt::registry&) {
    if (!ImGui::Begin("Console", &IsVisible)) {
        ImGui::End();
        return;
    }

    // Collect the entries to show while holding the log lock, then release it before drawing.
    std::vector<LogEntry> visibleEntries{};
    uint32_t infoCount{};
    uint32_t warningCount{};
    uint32_t errorCount{};
    bool hasNewEntries{false};
    {
        const auto log{Log::GetEntries()};
        hasNewEntries = log.Revision() != _lastSeenRevision;
        _lastSeenRevision = log.Revision();

        visibleEntries.reserve(log.Entries().size());
        for (const auto& entry : log.Entries()) {
            switch (entry.Level) {
                case LogLevel::Info:    infoCount += entry.RepeatCount; break;
                case LogLevel::Warning: warningCount += entry.RepeatCount; break;
                case LogLevel::Error:   errorCount += entry.RepeatCount; break;
            }

            const bool isLevelShown{(entry.Level == LogLevel::Info && _showInfo) ||
                                    (entry.Level == LogLevel::Warning && _showWarnings) ||
                                    (entry.Level == LogLevel::Error && _showErrors)};
            if (isLevelShown && EditorWidgets::ContainsIgnoreCase(entry.Message, _filter.data())) {
                visibleEntries.push_back(entry);
            }
        }
    }

    _drawToolbar(infoCount, warningCount, errorCount);
    ImGui::Separator();

    ImGui::BeginChild("##ConsoleLog", ImVec2{0.f, 0.f}, ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar);
    // Scroll values are still those of the previous frame here: follow new messages only if the view was at the bottom,
    // so scrolling up to read older messages is not interrupted.
    const bool wasAtBottom{ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.f};

    if (visibleEntries.empty()) {
        EditorWidgets::EmptyState(_filter[0] != '\0' ? "No messages match the search." : "No messages.");
    } else {
        ImGui::PushFont(EditorTheme::GetFonts().Mono, 0.f);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{ImGui::GetStyle().ItemSpacing.x, 2.f});

        constexpr ImGuiTableFlags tableFlags{ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings};
        if (ImGui::BeginTable("##LogTable", 3, tableFlags)) {
            ImGui::TableSetupColumn("Icon", ImGuiTableColumnFlags_WidthFixed, ImGui::GetTextLineHeight());
            ImGui::TableSetupColumn("Time", ImGuiTableColumnFlags_WidthFixed);
            ImGui::TableSetupColumn("Message", ImGuiTableColumnFlags_WidthStretch);

            // Only the visible rows are submitted.
            ImGuiListClipper clipper{};
            clipper.Begin(static_cast<int>(visibleEntries.size()));
            while (clipper.Step()) {
                for (int row{clipper.DisplayStart}; row < clipper.DisplayEnd; ++row) {
                    const auto& entry{visibleEntries[static_cast<std::size_t>(row)]};
                    ImGui::TableNextRow();
                    ImGui::PushID(row);

                    ImGui::TableNextColumn();
                    EditorWidgets::InlineIcon(LevelIcon(entry.Level), LevelColor(entry.Level));

                    ImGui::TableNextColumn();
                    ImGui::TextColored(EditorTheme::Colors::TextMuted, "%s", FormatTimestamp(entry.Timestamp).c_str());

                    ImGui::TableNextColumn();
                    ImGui::PushStyleColor(ImGuiCol_Text, entry.Level == LogLevel::Info ? EditorTheme::Colors::Text : LevelColor(entry.Level));
                    ImGui::TextUnformatted(entry.Message.c_str());
                    ImGui::PopStyleColor();
                    if (entry.RepeatCount > 1) {
                        ImGui::SameLine();
                        ImGui::TextColored(EditorTheme::Colors::TextMuted, "(x%u)", entry.RepeatCount);
                    }

                    if (ImGui::BeginPopupContextItem("##EntryMenu")) {
                        if (ImGui::MenuItem("Copy message")) {
                            ImGui::SetClipboardText(entry.Message.c_str());
                        }
                        ImGui::EndPopup();
                    }
                    ImGui::PopID();
                }
            }
            ImGui::EndTable();
        }

        ImGui::PopStyleVar();
        ImGui::PopFont();
    }

    if (hasNewEntries && wasAtBottom) {
        ImGui::SetScrollHereY(1.f);
    }

    ImGui::EndChild();
    ImGui::End();
}

void ConsolePanel::_drawToolbar(const uint32_t infoCount, const uint32_t warningCount, const uint32_t errorCount) {
    if (ImGui::Button("Clear")) {
        Log::Clear();
    }
    ImGui::SameLine();
    if (ImGui::Button("Copy all")) {
        std::string text{};
        const auto log{Log::GetEntries()};
        for (const auto& entry : log.Entries()) {
            text += std::format("[{}] {}\n", FormatTimestamp(entry.Timestamp), entry.Message);
        }
        ImGui::SetClipboardText(text.c_str());
    }
    ImGui::SetItemTooltip("Copy the whole log to the clipboard");

    ImGui::SameLine(0.f, ImGui::GetStyle().ItemSpacing.x * 2.f);
    SeverityToggle("info", EditorWidgets::Icon::Info, EditorTheme::Colors::Info, infoCount, _showInfo, "Show messages");
    ImGui::SameLine(0.f, 2.f);
    SeverityToggle("warnings", EditorWidgets::Icon::Warning, EditorTheme::Colors::Warning, warningCount, _showWarnings, "Show warnings");
    ImGui::SameLine(0.f, 2.f);
    SeverityToggle("errors", EditorWidgets::Icon::Error, EditorTheme::Colors::Error, errorCount, _showErrors, "Show errors");

    ImGui::SameLine(0.f, ImGui::GetStyle().ItemSpacing.x * 2.f);
    EditorWidgets::SearchField("ConsoleSearch", _filter, "Filter messages...");
}
