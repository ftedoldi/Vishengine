#pragma once

#include <filesystem>

/**
 * \brief Which scene is edited.
 */
struct OpenScene {
    /**
     * \brief The file that the scene was opened from or saved in the last time, empty when it has none yet.
     */
    std::filesystem::path Path{};
};
