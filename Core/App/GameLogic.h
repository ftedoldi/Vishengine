#pragma once

#include "Core/App/Engine.h"

#include <entt/entt.hpp>

#include <functional>

/**
 * \brief The systems of a game, in their order. It is called in every frame of the game, after the input and before the
 *  simulation. FrameTime says how many steps the simulation makes in the frame, which can be none.
 */
using GameLogic = std::move_only_function<void(entt::registry&)>;

/**
 * \brief Starts a game in the loaded scene, whose world transforms may not be computed yet: makes its resources and its
 *  systems, and gives the logic that owns them, which the engine outlives. An editor starts it again at every Play.
 */
using GameStart = std::move_only_function<GameLogic(Engine&)>;
