#pragma once

/**
 * \brief What the user asks of the application. The events are sent with enqueue() of the dispatcher, always, and
 *  delivered at the beginning of the next frame.
 */
namespace ApplicationEvents {

/**
 * \brief The user asked to close the application.
 */
struct ExitRequestedEvent {};

}
