#pragma once

#include <cstdint>

/**
 * \brief The names of what a scene file has around the components, and the version of the format. See
 *  Docs/Serialization.md.
 */
namespace VE::SceneFormat {

/**
 * \brief The version that is written. A file with a higher one is not read.
 */
inline constexpr uint32_t Version{1};

inline constexpr const char* VersionKey{"Version"};
inline constexpr const char* EntitiesKey{"Entities"};

/**
 * \brief The registered resources of the scene. A file may have none.
 */
inline constexpr const char* SettingsKey{"Settings"};

/**
 * \brief The number of an entity, which the others refer to it by. It says nothing out of its file.
 */
inline constexpr const char* NumberKey{"Id"};
inline constexpr const char* ComponentsKey{"Components"};

}
