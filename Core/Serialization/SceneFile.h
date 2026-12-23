#pragma once

#include <entt/entt.hpp>

#include <expected>
#include <filesystem>
#include <string>
#include <vector>

namespace VE::Serialization {

/**
 * \brief The extension of the scene files.
 */
inline constexpr const char* SceneExtension{".scene"};

/**
 * \brief Tells a scene from a model, by the name of the file.
 * \param path The file.
 * \return Whether it has the extension of a scene.
 */
[[nodiscard]] bool IsSceneFile(const std::filesystem::path& path);

/**
 * \brief Saves a scene in a file: see WriteScene(). The directories that are missing are made. When it fails, the file
 *  that was there stays as it was.
 * \param registry The registry of the scene.
 * \param path The file.
 * \return Nothing, or why it could not be saved.
 */
std::expected<void, std::string> SaveScene(const entt::registry& registry, const std::filesystem::path& path);

/**
 * \brief Adds the entities of a scene file to a registry: see ReadScene().
 * \param registry The registry that gets the entities. When it fails, it stays as it was.
 * \param path The file.
 * \return The entities, in the order of the file, or why it could not be loaded.
 */
std::expected<std::vector<entt::entity>, std::string> LoadScene(entt::registry& registry, const std::filesystem::path& path);

}
