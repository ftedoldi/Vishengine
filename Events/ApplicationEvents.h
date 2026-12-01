#pragma once

// Sent through the dispatcher, always with enqueue(): they are delivered at the beginning of the next frame (see Engine).
namespace ApplicationEvents {

// The user asked to close the application.
struct ExitRequestedEvent {};

}
