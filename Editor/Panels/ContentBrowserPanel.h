#pragma once

#include "IPanel.h"

#include <array>
#include <chrono>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

/**
 * \brief Browses the folder of the assets. A double click opens a folder or a scene, or adds a model to the scene. A
 *  model can also be dragged into the scene panel.
 */
class ContentBrowserPanel final : public IPanel {
public:
    /**
     * \brief Makes the panel, which shows a folder and what is in it.
     * \param assetsRoot The folder to browse. The panel never shows what is out of it.
     */
    explicit ContentBrowserPanel(const std::filesystem::path& assetsRoot);

    void OnRender(entt::dispatcher& dispatcher, entt::registry& registry) override;

private:
    struct Entry {
        std::filesystem::path Path{};
        std::string Name{};
        bool IsDirectory{};
    };

    void _drawDirectoryTree(const std::filesystem::path& directory);

    void _drawNavigationBar();

    void _drawContents(entt::dispatcher& dispatcher);

    // Asks before the scene that is edited goes.
    void _drawOpenScenePopup(entt::dispatcher& dispatcher);

    const std::vector<std::filesystem::path>& _getSubdirectories(const std::filesystem::path& directory);

    void _navigateTo(const std::filesystem::path& directory);

    // Re-reads the current directory when it changed, when asked to, or periodically to pick up external changes.
    void _refreshIfNeeded(bool force = false);

    std::filesystem::path _assetsRoot{};

    std::filesystem::path _currentDirectory{};

    std::filesystem::path _selectedPath{};

    // The one that the user is asked about, empty when they are not.
    std::filesystem::path _sceneToOpen{};

    std::vector<Entry> _entries{};

    // Subfolders of every folder shown in the tree, read again together with the entries.
    std::unordered_map<std::string, std::vector<std::filesystem::path>> _subdirectoriesCache{};

    std::chrono::steady_clock::time_point _lastRefresh{};

    std::array<char, 128> _search{};

    float _thumbnailSize{72.f};
};
