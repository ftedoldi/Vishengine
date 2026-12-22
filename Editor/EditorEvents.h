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

}
