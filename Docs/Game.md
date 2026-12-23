# A game on the engine

A game is a library over `VishengineCore`, as the editor is: components, resources and systems of its own. The engine and the editor never
include it. Two programs run it: the game alone, and the editor with the game in it. This document says how it is put together, what
happens when it is played in the editor, and why.

## The project

A game is a project of its own, with the engine in a folder of it (a git submodule):

    cmake_minimum_required(VERSION 3.28)
    project(Balloons)

    add_subdirectory(Vishengine)

    file(GLOB_RECURSE GAME_FILES CONFIGURE_DEPENDS Game/*.h Game/*.cpp)
    add_library(BalloonsGame STATIC ${GAME_FILES})
    target_include_directories(BalloonsGame PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(BalloonsGame PUBLIC VishengineCore)

    add_executable(Balloons Main.cpp)
    target_link_libraries(Balloons PRIVATE BalloonsGame)

    add_executable(BalloonsEditor EditorMain.cpp)
    target_link_libraries(BalloonsEditor PRIVATE BalloonsGame VishengineEditor)

    foreach(application Balloons BalloonsEditor)
        vishengine_prepare_application(${application})
    endforeach()

- **The assets are the ones of the game.** `VISHENGINE_RESOURCE_ROOT` is the folder that has `Assets/`, by default the root of the project that is
  built. The editor saves the scenes there, and a scene names its models from there. A game has no default scene unless it puts one in
  `Assets/Default/DefaultScene.gltf`: without it the programs start with an empty scene.
- **`vishengine_prepare_application`** (`CMake/PrepareApplication.cmake`) puts the compiled shaders, the assets, the fonts and the shared
  libraries beside the program. The programs of the engine go through it too.
- The editor, the player, the benchmarks and the tests of the engine are not built in a game (`VISHENGINE_BUILD_APPLICATIONS`,
  `VISHENGINE_BUILD_TESTS`). For this the build never uses the root of CMake, which is the folder of the game
  (`Architecture.TheBuildMayBeAPartOfAnother`).

## The programs

    int main(const int argc, char** argv) {
        try {
            BalloonsGame::RegisterComponents();
            Game game{CommandLine::GetScenePath(argc, argv), BalloonsGame::Start};
            game.Run();
        } catch (const std::exception& exception) {
            Log::Error("{}", exception.what());
            return EXIT_FAILURE;
        }
        return EXIT_SUCCESS;
    }

The one of the editor has `EditorApplication editor{...}` in place of `Game game{...}`, and nothing else changes. The components are registered first,
because the application loads the first scene in its constructor (see [Serialization.md](Serialization.md)).

What a game decides for each of its scenes, and is on no entity, is registered with `VE::Reflection::RegisterSettings`: it is in the panel
*Scene Settings* of the editor, and in the file of the scene. A scene in which nobody changed it does not have it, so the start of the game
takes it with `registry.ctx().emplace<T>()`, which leaves the one of the scene and otherwise gives the default.

## The logic: one function, called in every frame

`GameStart` starts the game and gives its `GameLogic`, which the application calls in every frame (`Core/App/GameLogic.h`):

    GameLogic BalloonsGame::Start(Engine& engine) {
        return [crowd = CrowdSystem{&engine.GetThreadPool()}](entt::registry& registry) mutable {
            BalloonSystem::Update(registry);
            // After Balloon: where the balloons are.
            crowd.Update(registry);
        };
    }

It is the pipeline of the game: the only place that knows its systems and their order. The systems with a state belong to it, and go with it.

- **A function, and not a base class to derive from.** There is one thing to do, and who gives it needs no other name. The project keeps a callable only
  at the border of the application, and this is that border: no system sees it.
- **Before the simulation.** What the game decides is simulated and drawn in the same frame. What the simulation did is read in the next one, as the
  panels of the editor do. A second call after the simulation was not added, because nothing needs it yet.
- **Once in a frame, and not once in a step.** `FrameTime::FixedSteps` says how many steps the simulation makes: what moves counts them, and goes the
  same at any frame rate. A frame may have none, and the game is called all the same: a key pressed in it would be lost. The price: when a
  frame has more than one step, the game decides once for all of them.

## Played in the editor

`PlaySession` (`Editor/PlaySession.h`) runs the same logic in the frame of the editor.

| The user | What happens |
|---|---|
| opens the editor | the scene is edited: the game is not started, and its components are shown, changed and saved |
| Play, or a step | the scene is copied, the game is started, and its logic runs in every frame |
| Pause | the simulation and the game stop where they are; a step is one frame of the game with one step |
| Stop | the game is destroyed, and the scene is the copy again, with the same entity selected |
| opens another scene | the game is destroyed, and the new scene is edited |

- **The game is made again at every Play.** What a game remembers (the score, who was following whom) would otherwise reach the next one.
  Only the resources that it left in the context of the registry are still there, so its start gives them their first value
  (`insert_or_assign`, since `emplace` leaves what it finds).
- **The copy is the text of a scene file**, kept in memory (`SceneBeforePlay`). So there is one way to say what a scene is, and Stop is as
  right as saving and opening are. It also has the same limits: a component that is not registered, and the meshes made by code, are not
  in it. The alternative was to put back only what changed: faster, but what the game added to an entity without
  registering it would stay there.
- **A scene is not saved while it is played.** Once the game has run, the scene is no longer the one that was edited, and Ctrl+S would write it over the
  level. What is changed during the play goes at Stop.
- **The game hears its part of the input.** Only while the cursor is over the viewport, and not while the right or the middle button move
  the camera of the editor. A name written in the inspector must not make the character walk, so while a text is written the game has the
  mouse but not the keys (`ScenePanelInputState::HasKeyboard`). The other way round, over the viewport ImGui does not have the arrows and
  the space bar, with which it goes from a button to another and presses it. The clicks are measured from the
  corner of the viewport, as from the one of the window when the game is alone.
- In the program of the game the logic runs also while the simulation is paused, since a menu of the game may be what paused it. In the editor it
  does not: there the pause is of who edits, and Play goes on.

What it costs, on a Ryzen 7 7745HX with an RTX 4050 Laptop, in Release with GCC 16.2, 2026-12-23:

| Scene | Play | Stop |
|---|---|---|
| the default one, 5 nodes | 0.1 ms | 3 ms |
| a model of 376 MB, 33,028 nodes | 55 ms | 3.6 s |

Stop takes as long as importing the models (3.3 s for that one), because it reads them again. Keeping their meshes from Play to Stop would save it, for
some code that no scene has needed yet.

## What is not there

- In the editor a game is seen from the camera of the editor, never from its own.
- A game cannot go from a scene to another: `Game` chooses the camera at the start only, and `Engine::OpenScene` takes away the cameras of the old one.
