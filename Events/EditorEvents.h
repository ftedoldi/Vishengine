#pragma once

#include "Components/RenderingComponents.h"

#include <filesystem>

namespace EditorEvents {

// An editor viewport (e.g. the Scene panel) changed size: the framebuffer it displays, and the projection of the camera
// rendering into it, must follow. The size is in framebuffer pixels.
struct ViewportResizedEvent {
    FramebufferID Framebuffer{};

    int32_t Width{};

    int32_t Height{};
};

// The user asked to close the application (File > Exit).
struct ExitRequestedEvent {};

// The user asked to add a model file to the scene (e.g. from the Content Browser).
// Enqueued, not triggered: the import creates entities, which must not happen while panels iterate the registry.
struct ImportModelRequestedEvent {
    std::filesystem::path ModelPath{};
};

}
