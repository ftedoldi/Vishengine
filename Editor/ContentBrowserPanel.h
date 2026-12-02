#pragma once

#include "IPanel.h"

#include <array>
#include <chrono>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

/**
 * @brief Browses the Assets folder (bottom panel): folder tree on the left, contents grid on the right.
 *
 * Double-click a folder to open it, double-click a model (or drag it into the Scene panel) to add it to the scene.
 */
class ContentBrowserPanel final : public IPanel {
public:
    explicit ContentBrowserPanel(const std::filesystem::path& assetsRoot);

    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;

private:
    struct Entry {
        std::filesystem::path Path{};
        std::string Name{};
        bool IsDirectory{};
    };

    void _drawDirectoryTree(const std::filesystem::path& directory);

    const std::vector<std::filesystem::path>& _getSubdirectories(const std::filesystem::path& directory);

    void _drawNavigationBar();

    void _drawContents(entt::dispatcher& dispatcher);

    void _navigateTo(const std::filesystem::path& directory);

    // Re-reads the current directory when it changed, when asked to, or periodically to pick up external changes.
    void _refreshIfNeeded(bool force = false);

    std::filesystem::path _assetsRoot{};

    std::filesystem::path _currentDirectory{};

    std::filesystem::path _selectedPath{};

    std::vector<Entry> _entries{};

    // Subfolders of every folder shown in the tree, read again together with the entries.
    std::unordered_map<std::string, std::vector<std::filesystem::path>> _subdirectoriesCache{};

    std::chrono::steady_clock::time_point _lastRefresh{};

    std::array<char, 128> _search{};

    float _thumbnailSize{72.f};
};
