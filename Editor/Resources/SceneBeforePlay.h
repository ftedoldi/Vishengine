#pragma once

#include <optional>
#include <string>

/**
 * \brief The scene as it was when the user started the simulation, to go back to it.
 */
struct SceneBeforePlay {
    /**
     * \brief The scene, as VE::Serialization::WriteScene() writes it. Empty while the scene is edited.
     */
    std::optional<std::string> Copy{};
};
