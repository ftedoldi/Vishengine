#pragma once

#include <filesystem>

/**
 * \brief What the user asks of the editor. The events are sent with enqueue() of the dispatcher, always, and delivered
 *  at the beginning of the next frame.
 */
namespace EditorEvents {

/**
 * \brief The user asked to add a model to the scene, e.g. from the content browser.
 */
struct ImportModelRequestedEvent {
    /**
     * \brief The file of the model.
     */
    std::filesystem::path ModelPath{};
};

/**
 * \brief The user asked to open a scene in place of the one that is edited.
 */
struct OpenSceneRequestedEvent {
    /**
     * \brief The file of the scene.
     */
    std::filesystem::path ScenePath{};
};

/**
 * \brief The user asked to end the simulation, and to go back to the scene as it was before.
 */
struct StopRequestedEvent {};

/**
 * \brief The user asked to save the scene.
 */
struct SaveSceneRequestedEvent {
    /**
     * \brief The file to save it in, which may be there already.
     */
    std::filesystem::path ScenePath{};
};

}
