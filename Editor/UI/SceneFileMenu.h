#pragma once

#include <entt/entt.hpp>

#include <array>
#include <filesystem>

/**
 * \brief The part of the File menu that saves the scene, with the window that asks for the name of a new file. A scene is
 *  not saved while it is played: the game has changed it.
 */
class SceneFileMenu {
public:
    /**
     * \brief Makes the menu.
     * \param assetsRoot The folder of the assets: the new scenes go in its folder Scenes.
     */
    explicit SceneFileMenu(const std::filesystem::path& assetsRoot);

    /**
     * \brief Draws the items, in a menu that is open.
     * \param dispatcher Gets the events of what the user asks.
     * \param registry The registry of the scene.
     */
    void DrawItems(entt::dispatcher& dispatcher, const entt::registry& registry);

    /**
     * \brief Draws the window that asks for the name, while it is open, and hears Ctrl+S. Once in every frame.
     * \param dispatcher Gets the events of what the user asks.
     * \param registry The registry of the scene.
     */
    void Update(entt::dispatcher& dispatcher, const entt::registry& registry);

private:
    // In the file that the scene has. Asks for the name when it has none.
    void _save(entt::dispatcher& dispatcher, const entt::registry& registry);

    void _askForTheName(const entt::registry& registry);

    void _drawNamePopup(entt::dispatcher& dispatcher);

    std::filesystem::path _scenesDirectory{};

    std::array<char, 128> _name{};

    bool _openNamePopup{false};
};
