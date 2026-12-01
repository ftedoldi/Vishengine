#pragma once

#include <filesystem>

// Sent through the dispatcher, always with enqueue(): they are delivered at the beginning of the next frame (see Game).
namespace EditorEvents {

// The user asked to close the application (File > Exit).
struct ExitRequestedEvent {};

// The user asked to add a model file to the scene (e.g. from the Content Browser).
struct ImportModelRequestedEvent {
    std::filesystem::path ModelPath{};
};

}
