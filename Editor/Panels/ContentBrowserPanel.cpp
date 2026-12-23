#include "ContentBrowserPanel.h"

#include "Editor/UI/EditorDragDrop.h"
#include "Editor/UI/EditorTheme.h"
#include "Editor/UI/EditorWidgets.h"
#include "Core/Serialization/SceneFile.h"
#include "Editor/EditorEvents.h"
#include "Platform/Paths.h"

#include "imgui.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <string_view>
#include <system_error>

namespace {

using EditorWidgets::Icon;

std::string ToLower(std::string text) {
    std::ranges::transform(text, text.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

bool HasExtension(const std::filesystem::path& path, const std::initializer_list<std::string_view> extensions) {
    const auto extension{ToLower(Paths::ToUtf8(path.extension()))};
    return std::ranges::any_of(extensions, [&extension](const std::string_view candidate) { return extension == candidate; });
}

bool IsModelFile(const std::filesystem::path& path) {
    return HasExtension(path, {".obj", ".fbx", ".gltf", ".glb", ".dae", ".3ds", ".blend", ".ply", ".stl"});
}

bool IsImageFile(const std::filesystem::path& path) {
    return HasExtension(path, {".png", ".jpg", ".jpeg", ".tga", ".bmp", ".hdr", ".psd", ".gif"});
}

const char* GetEntryHint(const std::filesystem::path& path, const bool isDirectory) {
    if (isDirectory) {
        return "\nDouble-click to open";
    }
    if (VE::Serialization::IsSceneFile(path)) {
        return "\nDouble-click to open it in place of the scene";
    }
    return IsModelFile(path) ? "\nDouble-click or drag into the Scene to add it" : "";
}

std::pair<Icon, ImVec4> GetEntryIcon(const std::filesystem::path& path, const bool isDirectory) {
    if (isDirectory) {
        return {Icon::Folder, EditorTheme::Colors::Folder};
    }
    if (VE::Serialization::IsSceneFile(path)) {
        return {Icon::World, EditorTheme::Colors::Accent};
    }
    if (IsModelFile(path)) {
        return {Icon::Model, EditorTheme::Colors::Mesh};
    }
    if (IsImageFile(path)) {
        return {Icon::Image, EditorTheme::Colors::Camera};
    }
    return {Icon::File, EditorTheme::Colors::File};
}

// Shortens text with "..." so that it fits in maxWidth.
std::string FitText(const std::string_view text, const float maxWidth) {
    if (ImGui::CalcTextSize(text.data(), text.data() + text.size()).x <= maxWidth) {
        return std::string{text};
    }
    std::string shortened{text};
    while (!shortened.empty() && ImGui::CalcTextSize((shortened + "...").c_str()).x > maxWidth) {
        shortened.pop_back();
    }
    return shortened + "...";
}

}

ContentBrowserPanel::ContentBrowserPanel(const std::filesystem::path& assetsRoot)
    : _assetsRoot{assetsRoot}, _currentDirectory{assetsRoot} {}

void ContentBrowserPanel::OnRender(entt::dispatcher& dispatcher, entt::registry&) {
    if (!ImGui::Begin("Content Browser", &IsVisible)) {
        ImGui::End();
        return;
    }

    std::error_code error{};
    if (!std::filesystem::is_directory(_assetsRoot, error)) {
        EditorWidgets::EmptyState("The Assets folder was not found.");
        ImGui::End();
        return;
    }
    if (!std::filesystem::is_directory(_currentDirectory, error)) {
        _navigateTo(_assetsRoot);
    }
    _refreshIfNeeded();

    constexpr ImGuiTableFlags layoutFlags{ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_NoSavedSettings};
    if (ImGui::BeginTable("##ContentBrowserLayout", 2, layoutFlags)) {
        ImGui::TableSetupColumn("Folders", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 12.f);
        ImGui::TableSetupColumn("Contents", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableNextRow();

        ImGui::TableNextColumn();
        ImGui::BeginChild("##FolderTree");
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{ImGui::GetStyle().FramePadding.x, 3.f});
        _drawDirectoryTree(_assetsRoot);
        ImGui::PopStyleVar();
        ImGui::EndChild();

        ImGui::TableNextColumn();
        _drawNavigationBar();
        ImGui::Separator();
        ImGui::BeginChild("##Contents");
        _drawContents(dispatcher);
        ImGui::EndChild();

        ImGui::EndTable();
    }
    _drawOpenScenePopup(dispatcher);

    ImGui::End();
}

void ContentBrowserPanel::_drawDirectoryTree(const std::filesystem::path& directory) {
    // Copied: the cache may be refreshed while the tree is drawn.
    const auto subdirectories{_getSubdirectories(directory)};

    ImGuiTreeNodeFlags flags{ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick |
                             ImGuiTreeNodeFlags_SpanFullWidth | ImGuiTreeNodeFlags_FramePadding};
    if (subdirectories.empty()) {
        flags |= ImGuiTreeNodeFlags_Leaf;
    }
    if (directory == _currentDirectory) {
        flags |= ImGuiTreeNodeFlags_Selected;
    }
    if (directory == _assetsRoot) {
        flags |= ImGuiTreeNodeFlags_DefaultOpen;
    }

    const std::string name{directory == _assetsRoot ? "Assets" : Paths::ToUtf8(directory.filename())};
    const float iconLeft{ImGui::GetCursorScreenPos().x + ImGui::GetTreeNodeToLabelSpacing()};
    const bool isOpen{ImGui::TreeNodeEx(Paths::ToUtf8(directory).c_str(), flags, "      %s", name.c_str())};
    const float iconSize{ImGui::GetTextLineHeight() * 0.9f};
    EditorWidgets::DrawIcon(ImGui::GetWindowDrawList(), Icon::Folder,
                            ImVec2{iconLeft + iconSize * 0.5f, ImGui::GetItemRectMin().y + ImGui::GetItemRectSize().y * 0.5f},
                            iconSize, EditorWidgets::ToU32(EditorTheme::Colors::Folder));
    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
        _navigateTo(directory);
    }

    if (isOpen) {
        for (const auto& subdirectory : subdirectories) {
            _drawDirectoryTree(subdirectory);
        }
        ImGui::TreePop();
    }
}

void ContentBrowserPanel::_drawNavigationBar() {
    // Back to the parent folder.
    ImGui::BeginDisabled(_currentDirectory == _assetsRoot);
    if (ImGui::ArrowButton("##Up", ImGuiDir_Left)) {
        _navigateTo(_currentDirectory.parent_path());
    }
    ImGui::SetItemTooltip("Parent folder");
    ImGui::EndDisabled();
    ImGui::SameLine();

    // Breadcrumb: every folder from Assets to the current one.
    std::error_code error{};
    const auto relativePath{std::filesystem::relative(_currentDirectory, _assetsRoot, error)};
    std::vector<std::filesystem::path> crumbs{_assetsRoot};
    if (!error && relativePath != ".") {
        auto accumulated{_assetsRoot};
        for (const auto& part : relativePath) {
            accumulated /= part;
            crumbs.push_back(accumulated);
        }
    }

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{0.f, 0.f, 0.f, 0.f});
    for (std::size_t i{0}; i < crumbs.size(); ++i) {
        if (i > 0) {
            ImGui::SameLine(0.f, 0.f);
            EditorWidgets::InlineIcon(Icon::ChevronRight, EditorTheme::Colors::TextMuted);
            ImGui::SameLine(0.f, 0.f);
        }
        const std::string label{i == 0 ? "Assets" : Paths::ToUtf8(crumbs[i].filename())};
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::Button(label.c_str())) {
            _navigateTo(crumbs[i]);
        }
        ImGui::PopID();
    }
    ImGui::PopStyleColor();

    // Right side: search, thumbnail size and refresh.
    const float searchWidth{ImGui::GetFontSize() * 11.f};
    const float sliderWidth{ImGui::GetFontSize() * 7.f};
    const float refreshWidth{ImGui::CalcTextSize("Refresh").x + ImGui::GetStyle().FramePadding.x * 2.f};
    const float spacing{ImGui::GetStyle().ItemSpacing.x};
    const float rightWidth{searchWidth + sliderWidth + refreshWidth + spacing * 2.f};
    const float available{ImGui::GetContentRegionAvail().x};
    ImGui::SameLine(0.f, std::max(spacing, available - rightWidth));

    EditorWidgets::SearchField("ContentSearch", _search, "Search...", searchWidth);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(sliderWidth);
    ImGui::SliderFloat("##ThumbnailSize", &_thumbnailSize, 48.f, 128.f, "Size %.0f");
    ImGui::SetItemTooltip("Thumbnail size");
    ImGui::SameLine();
    if (ImGui::Button("Refresh")) {
        _refreshIfNeeded(true);
    }
}

void ContentBrowserPanel::_drawContents(entt::dispatcher& dispatcher) {
    std::vector<const Entry*> visibleEntries{};
    for (const auto& entry : _entries) {
        if (EditorWidgets::ContainsIgnoreCase(entry.Name, _search.data())) {
            visibleEntries.push_back(&entry);
        }
    }
    if (visibleEntries.empty()) {
        EditorWidgets::EmptyState(_search[0] != '\0' ? "Nothing matches the search." : "This folder is empty.");
        return;
    }

    const auto& style{ImGui::GetStyle()};
    const float tileWidth{_thumbnailSize + style.FramePadding.x * 2.f};
    const float labelHeight{ImGui::GetTextLineHeightWithSpacing()};
    const float tileHeight{_thumbnailSize + labelHeight + style.FramePadding.y * 2.f};
    const float spacing{style.ItemSpacing.x};
    const int columns{std::max(1, static_cast<int>((ImGui::GetContentRegionAvail().x + spacing) / (tileWidth + spacing)))};

    std::filesystem::path navigateTarget{};
    for (std::size_t i{0}; i < visibleEntries.size(); ++i) {
        const auto& entry{*visibleEntries[i]};
        if (i % static_cast<std::size_t>(columns) != 0) {
            ImGui::SameLine(0.f, spacing);
        }

        ImGui::PushID(Paths::ToUtf8(entry.Path).c_str());
        const ImVec2 tileMin{ImGui::GetCursorScreenPos()};
        const bool clicked{ImGui::InvisibleButton("##Tile", ImVec2{tileWidth, tileHeight})};
        const bool hovered{ImGui::IsItemHovered()};
        const bool isSelected{_selectedPath == entry.Path};
        if (clicked) {
            _selectedPath = entry.Path;
        }

        auto* const drawList{ImGui::GetWindowDrawList()};
        const ImVec2 tileMax{tileMin.x + tileWidth, tileMin.y + tileHeight};
        if (isSelected) {
            drawList->AddRectFilled(tileMin, tileMax, ImGui::GetColorU32(ImGuiCol_Header), style.FrameRounding);
        } else if (hovered) {
            drawList->AddRectFilled(tileMin, tileMax, ImGui::GetColorU32(ImGuiCol_FrameBg), style.FrameRounding);
        }

        const auto [icon, iconColor]{GetEntryIcon(entry.Path, entry.IsDirectory)};
        const ImVec2 iconCenter{tileMin.x + tileWidth * 0.5f, tileMin.y + style.FramePadding.y + _thumbnailSize * 0.5f};
        EditorWidgets::DrawIcon(drawList, icon, iconCenter, _thumbnailSize * 0.7f, EditorWidgets::ToU32(iconColor));

        const std::string label{FitText(entry.Name, tileWidth - style.FramePadding.x)};
        const ImVec2 labelSize{ImGui::CalcTextSize(label.c_str())};
        drawList->AddText(ImVec2{tileMin.x + (tileWidth - labelSize.x) * 0.5f, tileMin.y + style.FramePadding.y + _thumbnailSize + 2.f},
                          ImGui::GetColorU32(ImGuiCol_Text), label.c_str());

        if (hovered) {
            ImGui::SetItemTooltip("%s%s", entry.Name.c_str(), GetEntryHint(entry.Path, entry.IsDirectory));
        }

        const bool isModel{!entry.IsDirectory && IsModelFile(entry.Path)};
        const bool isScene{!entry.IsDirectory && VE::Serialization::IsSceneFile(entry.Path)};
        if (isModel) {
            EditorDragDrop::ModelSource(entry.Path);
        }
        if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            if (entry.IsDirectory) {
                navigateTarget = entry.Path;
            } else if (isModel) {
                dispatcher.enqueue<EditorEvents::ImportModelRequestedEvent>({entry.Path});
            } else if (isScene) {
                _sceneToOpen = entry.Path;
            }
        }

        if (ImGui::BeginPopupContextItem("##TileContext")) {
            _selectedPath = entry.Path;
            if (entry.IsDirectory && ImGui::MenuItem("Open")) {
                navigateTarget = entry.Path;
            }
            if (isScene && ImGui::MenuItem("Open scene")) {
                _sceneToOpen = entry.Path;
            }
            if (isModel && ImGui::MenuItem("Add to scene")) {
                dispatcher.enqueue<EditorEvents::ImportModelRequestedEvent>({entry.Path});
            }
            if (ImGui::MenuItem("Copy path")) {
                auto text{Paths::ToUtf8(entry.Path)};
                std::ranges::replace(text, '\\', '/');
                ImGui::SetClipboardText(text.c_str());
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }

    // Navigate after the loop: it replaces the entries being iterated.
    if (!navigateTarget.empty()) {
        _navigateTo(navigateTarget);
    }
}

const std::vector<std::filesystem::path>& ContentBrowserPanel::_getSubdirectories(const std::filesystem::path& directory) {
    const auto [it, inserted]{_subdirectoriesCache.try_emplace(Paths::ToUtf8(directory))};
    if (inserted) {
        std::error_code error{};
        for (std::filesystem::directory_iterator entry{directory, std::filesystem::directory_options::skip_permission_denied, error}, end{};
             !error && entry != end; entry.increment(error)) {
            std::error_code typeError{};
            if (entry->is_directory(typeError)) {
                it->second.push_back(entry->path());
            }
        }
        std::ranges::sort(it->second);
    }
    return it->second;
}

void ContentBrowserPanel::_navigateTo(const std::filesystem::path& directory) {
    // Never leave the Assets folder.
    std::error_code error{};
    const auto relativePath{std::filesystem::relative(directory, _assetsRoot, error)};
    const bool isInsideAssets{!error && !relativePath.empty() && *relativePath.begin() != ".."};
    _currentDirectory = isInsideAssets ? directory : _assetsRoot;
    _selectedPath.clear();
    _refreshIfNeeded(true);
}

void ContentBrowserPanel::_refreshIfNeeded(const bool force) {
    using namespace std::chrono_literals;
    const auto now{std::chrono::steady_clock::now()};
    if (!force && now - _lastRefresh < 2s) {
        return;
    }
    _lastRefresh = now;

    _subdirectoriesCache.clear();
    _entries.clear();
    std::error_code error{};
    for (std::filesystem::directory_iterator it{_currentDirectory, std::filesystem::directory_options::skip_permission_denied, error}, end{};
         !error && it != end; it.increment(error)) {
        std::error_code typeError{};
        _entries.push_back(Entry{it->path(), Paths::ToUtf8(it->path().filename()), it->is_directory(typeError)});
    }

    // Folders first, then files, alphabetically.
    std::ranges::sort(_entries, [](const Entry& a, const Entry& b) {
        if (a.IsDirectory != b.IsDirectory) {
            return a.IsDirectory;
        }
        return ToLower(a.Name) < ToLower(b.Name);
    });
}

void ContentBrowserPanel::_drawOpenScenePopup(entt::dispatcher& dispatcher) {
    constexpr const char* popup{"Open Scene"};
    if (!_sceneToOpen.empty() && !ImGui::IsPopupOpen(popup)) {
        ImGui::OpenPopup(popup);
    }
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2{0.5f, 0.5f});
    if (!ImGui::BeginPopupModal(popup, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
        return;
    }
    ImGui::Text("Open %s?", Paths::ToUtf8(_sceneToOpen.filename()).c_str());
    ImGui::TextColored(EditorTheme::Colors::TextMuted, "What was not saved of the scene that is open is lost.");
    const ImVec2 buttonSize{ImGui::GetFontSize() * 8.f, 0.f};
    const bool isConfirmed{ImGui::Button("Open", buttonSize)};
    ImGui::SameLine();
    const bool isCanceled{ImGui::Button("Cancel", buttonSize) || ImGui::IsKeyPressed(ImGuiKey_Escape)};
    if (isConfirmed) {
        dispatcher.enqueue<EditorEvents::OpenSceneRequestedEvent>({_sceneToOpen});
    }
    if (isConfirmed || isCanceled) {
        _sceneToOpen.clear();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}
