# Vishengine

A 3D engine written in modern C++26, built on OpenGL with an
entity–component–system (ECS) architecture and an integrated ImGui-based editor.

![Screenshot](Docs/EngineLook.png)

## Features

- **OpenGL 4.x renderer** via the [GLAD](https://github.com/Dav1dde/glad) loader
- **Entity–Component–System** architecture powered by [EnTT](https://github.com/skypjack/entt)
- **GPU-driven rendering**: instances are culled by a compute shader and drawn with
  multi-draw indirect, one call per material
- **Integrated editor** built with [Dear ImGui](https://github.com/ocornut/imgui)
  and [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo) for in-viewport
  object manipulation
- **Model loading** through [Assimp](https://github.com/assimp/assimp)
  — supports FBX, OBJ, glTF and many others
- **Texture loading** with [stb_image](https://github.com/nothings/stb)
- **Math** with [GLM](https://github.com/g-truc/glm), and the comparisons of floats with a tolerance under `Math/`
- **Windowing & input** through [GLFW](https://github.com/glfw/glfw)
- **Component library** covering cameras, lights, transforms, meshes and materials
- **GLSL shader pipeline** with automatic shader copying on build

## Project layout

```
.
├── Assets/               # Models, textures and other runtime assets
├── AssetStores/          # Owners of the meshes, materials and textures in use
├── Camera/               # Camera factory
├── Components/           # ECS components (Camera, Lights, Transforms, ...)
├── Coordinates/          # Transforms and conversions
├── Core/                 # Engine core (application loop, lifecycle)
├── DataStructures/       # Generic containers and helpers
├── Editor/               # The editor: UI, and its own components, resources and systems
├── Events/               # Event types
├── Libs/                 # Third-party dependencies (git submodules)
├── Math/                 # Comparing floats with a tolerance
├── Platform/             # Platform / windowing abstraction
├── RenderingComponents/  # What the rendering systems share, on the GPU
├── Resources/            # Singletons of the scene (registry context)
├── Shaders/GlslShaders/  # GLSL vertex/fragment/geometry/compute shaders
├── Systems/              # ECS systems (rendering, input, ...)
├── Tests/                # Automated tests (GoogleTest)
├── CMakeLists.txt
├── main.cpp              # The editor
└── PlayerMain.cpp        # The engine without the editor
```

## Architecture

The systems are independent: none of them calls, includes or knows another one. They
communicate through components, one-frame event entities and resources (the registry
context), and each declares what it reads and writes in its header. Their order, and
the reason for it, is only in the pipeline: the phases of `Engine`, put in order by the
application (`EditorApplication` or `Game`).

- The engine (`VishengineCore`) does not know the editor (`VishengineEditor`), which has its own
  components, resources and systems. `Vishengine` is the editor, `VishenginePlayer` shows a scene
  without it.
- The dispatcher is only for what is outside of the systems (window, editor). Events are
  always enqueued, and delivered at the sync point at the beginning of the frame.
- Transforms are created and changed only with `Core/TransformUtils.h`, so that no change goes
  unnoticed.
- Meshes, materials and textures are kept by the stores in `AssetStores/`. Components refer to
  them with handles, and an asset is released with the last component that refers to it.
- To destroy an entity during the frame, give it a `DeadTag`: it is destroyed, with its
  subtree, at the end of the frame.
- The registry signals only maintain invariants or fill reactive storages, see
  `Core/RegistryBindings.h`.

`Tests/Unit/ArchitectureTests.cpp` checks the rules that can be checked on the sources, and
`Tests/Unit/SystemContractTests.cpp` that the systems access exactly what they declare.

## Requirements

- A C++26 compiler: built and tested with GCC 15.2 (MinGW)
- [CMake](https://cmake.org/) **3.28** or newer
- An OpenGL 4.x capable GPU and up-to-date drivers
- Git (with submodule support)

On Linux you will also need the usual GLFW build dependencies, e.g. on
Debian/Ubuntu:

```bash
sudo apt install build-essential cmake xorg-dev libgl1-mesa-dev
```

## Building

Clone the repository **with submodules** — all third-party libraries live under
`Libs/` and are pulled in via `git submodule`:

```bash
git clone --recurse-submodules https://github.com/ftedoldi/Vishengine.git
cd Vishengine
```

If you already cloned without `--recurse-submodules`:

```bash
git submodule update --init --recursive
```

Then configure and build with CMake:

```bash
cmake -S . -B build
cmake --build build --config Release -j
```

The executable is placed at:

```
build/Vishengine/Vishengine        # (or Vishengine.exe on Windows)
```

Every build copies `Shaders/GlslShaders/`, `Assets/` and the editor fonts next
to the executable (and, on Windows, the shared libraries it depends on), so the output folder can
be moved or shipped on its own. At runtime the engine looks for these resources
next to the executable first and falls back to the source tree it was built from.

## Running

From the project root:

```bash
./build/Vishengine/Vishengine
```

With no arguments the bundled default scene (`Assets/Default/DefaultScene.gltf`)
is loaded. Any format supported by Assimp can be opened by passing its path:

```bash
./build/Vishengine/Vishengine path/to/model.glb
```

If the model cannot be loaded the engine logs the reason and falls back to the
default scene. More models can be added at runtime by dragging them from the
Content Browser into the Scene panel, or by double-clicking them.

## Using the editor

The window is split into the **Hierarchy** (scene tree), the **Scene** viewport,
the **Inspector** (components of the selected entity), the **Console** (engine
log) and the **Content Browser** (the `Assets/` folder). Panels can be closed,
re-docked and restored with *View > Reset Layout*; the layout is saved in
`editor_layout.ini` next to the executable.

| Action                         | Input                                        |
| ------------------------------ | -------------------------------------------- |
| Look around / fly              | Hold right mouse button, then W A S D, Q / E |
| Change fly speed               | Right mouse button + mouse wheel             |
| Pan / zoom                     | Middle mouse button / mouse wheel            |
| Select                         | Left click in the viewport or the hierarchy  |
| Move / rotate / scale gizmo    | W / E / R (T toggles world / local space)    |
| Snap while dragging the gizmo  | Hold Ctrl                                    |
| Delete the selection           | Del                                          |
| Clear the selection            | Esc                                          |
| Add a model to the scene       | Drag it from the Content Browser to the Scene |

The same list is available in *Help > Controls*. *Debug > Profiler* shows CPU and
GPU timings, *Debug > Culling Debug View* shows the frustum culling results.

## Tests

The automated tests use [GoogleTest](https://github.com/google/googletest)
(`Libs/googletest`) and are built by default; configure with
`-DVISHENGINE_BUILD_TESTS=OFF` to leave them out. If you cloned before they were
added, run `git submodule update --init Libs/googletest` first.

```bash
cmake -S . -B build
cmake --build build --config Debug -j
ctest --test-dir build -C Debug -j 8 --output-on-failure
```

| Executable              | CTest label | Contents                                                                                      |
| ----------------------- | ----------- | --------------------------------------------------------------------------------------------- |
| `VishengineUnitTests`   | `unit`      | Engine logic and editor panels. Needs neither a GPU nor a display                             |
| `VishengineOpenGLTests` | `opengl`    | GPU resources, rendering (checks the pixels), window, whole editor and the whole application  |

Run a single group with `ctest -L unit` or `ctest -L opengl`, or run the
executables under `build/Tests` directly (e.g. with `--gtest_filter=OctreeTest.*`).
The OpenGL tests briefly open some windows; they are skipped when an OpenGL 4.6
context is not available, unless the environment variable
`VISHENGINE_REQUIRE_OPENGL` is set to `1`.

A test named `DISABLED_*` documents a known bug: it describes the expected behavior
and fails until the bug is fixed, then the prefix is removed. There are none at the
moment.

## Dependencies

All third-party code is vendored as a submodule under `Libs/`:

| Library    | Purpose                          |
| ---------- | -------------------------------- |
| GLFW       | Windowing & input                |
| GLAD       | OpenGL function loader           |
| GLM        | Math (vectors, matrices, quats)  |
| Assimp     | Model importing                  |
| EnTT       | Entity–component–system          |
| Dear ImGui | Immediate-mode editor UI         |
| ImGuizmo   | 3D manipulation gizmos           |
| stb        | Image loading (`stb_image.h`)    |
| GoogleTest | Automated tests                  |

## License

<!-- TODO: pick a license (MIT / Apache-2.0 / etc.) and add a LICENSE file.
     Libraries under Libs/ keep their own respective licenses. -->
No license has been chosen yet.

## Author

Made by [@ftedoldi](https://github.com/ftedoldi).
