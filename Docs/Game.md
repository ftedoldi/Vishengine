# A game on the engine

A game is a library over `VishengineCore`, with components, resources and systems of its own. It lives in a project of
its own, which has the engine in a folder. Two programs run it: the game alone, and the editor with the game in it. The
engine and the editor never include it.

The examples are of a made-up game, *Balloons*.

## The project

Add the engine as a git submodule, and write a `CMakeLists.txt`:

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

- `vishengine_prepare_application` puts what a program needs beside it: shaders, assets, fonts, shared libraries.
- The assets are the ones of the game, in the folder `Assets/` at the root of its project (`VISHENGINE_RESOURCE_ROOT`
  names another one). The editor saves the scenes there. The scene that opens when none is asked is
  `Assets/Default/DefaultScene.gltf`, or an empty one.
- The programs and the tests of the engine are not built with the game.

## The two programs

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

The one of the editor is the same, with `EditorApplication editor{...}` in place of `Game game{...}`. Register the
components first: the application loads the scene when it is made. How to describe them is in
[Reflection.md](Reflection.md).

## The systems

A game gives the application one function, `Start`. It is called when the game begins, and gives back the *logic*:
another function, which is called in every frame.

    GameLogic BalloonsGame::Start(Engine& engine) {
        engine.GetRegistry().ctx().insert_or_assign(Score{});
        return [crowd = CrowdSystem{&engine.GetThreadPool()}](entt::registry& registry) mutable {
            BalloonSystem::Update(registry);
            // After Balloon: where the balloons are.
            crowd.Update(registry);
        };
    }

The logic is the pipeline of the game: the only place that knows its systems and their order. A system that keeps
something from a frame to the next is owned by it.

- **It runs before the simulation.** What the game decides is simulated and drawn in the same frame, and what the
  simulation did is read in the next one.
- **It runs once in a frame, not once in a step.** What moves with the simulation goes on by `FrameTime::FixedSteps`
  steps, which can be none; what follows the real time uses `DeltaSeconds`.
- **`Start` is called again at every Play of the editor.** The systems are new each time, but the resources of the
  registry are still there: give them their first value with `insert_or_assign`.
- **Settings of a scene** that the game registers with `RegisterSettings` may already be in it: `Start` takes them with
  `registry.ctx().emplace<T>()`, which keeps what is there and otherwise gives the default.

The rules for the systems are the ones of the engine: see [Architecture.md](Architecture.md). What Play, Pause and Stop
do in the editor is in [Editor.md](Editor.md).

## Limits

- In the editor a game is seen from the camera of the editor, not from its own. Alone, it is seen from the first camera
  of the scene.
- A game cannot go from a scene to another yet.
