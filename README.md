# Vishengine

A 3D engine in modern C++26 for games and physics simulations with a very large number of simple things. It has a Vulkan
renderer, its own physics of ropes, cloths and particles, and an editor.

![The editor](Docs/EngineLook.png)

## What it has

- **Entity-component-system** architecture, on [EnTT](https://github.com/skypjack/entt): the systems do not know each
  other, and tests check it.
- **GPU-driven renderer** on Vulkan 1.3: a compute shader decides what is seen, and objects that look the same are drawn
  together. Directional and point lights, cascaded shadows, light in linear colors with exposure and tone mapping. A sky made
  of air and sun, from noon to night, which lights the scene, and fog.
- **Particle physics** (XPBD) written in the engine: ropes, cloths and loose particles that collide with each other,
  with themselves and with solids and meshes. On several threads for what matters to a game, on the GPU for large
  effects.
- **Editor**: scene tree, inspector, gizmos, playing and stopping a scene, profiler.
- **Scene files** in readable JSON. The editor and the files know a component from its C++ struct, through the static
  reflection of C++26.
- **Models** in glTF, FBX, OBJ and the other formats of [Assimp](https://github.com/assimp/assimp).
- **Made to be built upon**: a game is a project of its own with the engine as a submodule, and gets an editor with its
  components in it.

## Documentation

| Page | Read it to |
|---|---|
| [Architecture](Docs/Architecture.md) | know the parts of the project and how they work together. Start here |
| [Editor](Docs/Editor.md) | use the editor, or add to it |
| [Game](Docs/Game.md) | write a game on the engine |
| [Rendering](Docs/Rendering.md) | understand how a scene is drawn, or add a shader |
| [Physics](Docs/Physics.md) | choose and tune what is simulated, or change the solvers |
| [Reflection](Docs/Reflection.md) | have a component in the editor and in the scene files |
| [Scene files](Docs/Serialization.md) | know what a scene file has |

What a class or a function does is written in its header.

## Requirements

- A C++26 compiler with static reflection. Built and tested with **GCC 16.2** (MinGW on Windows).
- [CMake](https://cmake.org/) 3.28 or newer, and Git.
- A GPU with **Vulkan 1.3**, with up-to-date drivers.
- The [Vulkan SDK](https://vulkan.lunarg.com/). CMake finds it through the environment variable `VULKAN_SDK`, or
  `-DVISHENGINE_VULKAN_SDK=<folder>` for one that is only unpacked.

On Debian and Ubuntu also `sudo apt install build-essential cmake xorg-dev libvulkan-dev glslc`.

## Building

The libraries are submodules:

```bash
git clone --recurse-submodules https://github.com/ftedoldi/Vishengine.git
cd Vishengine
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

In a clone made without them, first run `git submodule update --init --recursive`.

The programs are in `build/Vishengine/`, with everything that they need beside them, so the folder can be moved:

| Program | What it is |
|---|---|
| `Vishengine` | The editor |
| `VishenginePlayer` | Shows and simulates a scene, without the editor |
| `VishengineBenchmarks`, `VishenginePhysicsBenchmarks`, `VishengineSceneBenchmarks` | Times of a frame, of a step of the physics, of the scene files. Run them in Release; their arguments are at the top of their sources in `Benchmarks/` |

## Running

```bash
./build/Vishengine/Vishengine                       # the default scene
./build/Vishengine/Vishengine path/to/level.scene   # a scene
./build/Vishengine/Vishengine path/to/model.glb     # a model
```

`VishenginePlayer` takes the same arguments. How to move in the editor is in [Docs/Editor.md](Docs/Editor.md), and in
its menu *Help > Controls*.

## Tests

They are built by default (`-DVISHENGINE_BUILD_TESTS=OFF` leaves them out), with
[GoogleTest](https://github.com/google/googletest).

```bash
ctest --test-dir build -j 8 --output-on-failure   # all
ctest --test-dir build -L unit                    # without a GPU
```

| Program | What it tests |
|---|---|
| `VishengineUnitTests` | The logic of the engine, the panels of the editor, and the rules that the sources must follow. It needs neither a GPU nor a display |
| `VishengineGpuTests` | What is drawn, the physics on the GPU, the whole editor and the whole application. They briefly open windows, and are skipped without a GPU, unless `VISHENGINE_REQUIRE_GPU` is `1` |

The code is also checked with clang-tidy (`.clang-tidy`).

## Libraries

All of them are in `Libs/`, as submodules.

| Library | For |
|---|---|
| EnTT | Entities, components, runtime descriptions |
| GLFW | Window and input |
| Vulkan Memory Allocator | Memory of the GPU |
| GLM | Vectors, matrices, rotations |
| Assimp, stb | Models and images |
| yyjson | Scene files |
| unordered_dense | Hash maps |
| Dear ImGui, ImGuizmo | The interface of the editor |
| GoogleTest | Tests |

## License

No license has been chosen yet. The libraries in `Libs/` keep their own.

## Author

Made by [@ftedoldi](https://github.com/ftedoldi).
