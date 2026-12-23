#pragma once

/**
 * \brief Marks an entity that is not of the scene but of the application, e.g. the camera of the editor: it is not saved
 *  with the scene, nor are its children, and it stays when another scene is opened.
 */
struct NotSavedTag {};
