# Vishengine

A 3D engine written in modern C++26, built on Vulkan 1.3 with an
entity–component–system (ECS) architecture, its own XPBD particle physics on the CPU
and on the GPU, and an integrated ImGui-based editor. It is made for simple games and
physics simulations with a very large number of entities.

![Screenshot](Docs/EngineLook.png)

## Features

- **Vulkan 1.3 renderer** (dynamic rendering, synchronization2, timeline semaphores, push descriptors), with
  [VMA](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator) for the memory
- **Entity–Component–System** architecture powered by [EnTT](https://github.com/skypjack/entt)
- **GPU-driven rendering**: instances are culled by a compute shader and drawn with
  multi-draw indirect, one call per material. The camera, the lights and the materials
  reach the shaders in uniform and storage buffers, not one uniform at a time
- **Lighting and shadows**: up to 4 directional and 16 point lights, Blinn–Phong shading,
  and a shadow map for one directional light
- **Physics** written from scratch: XPBD (extended position based dynamics) with substeps,
  for ropes, cloths and loose particles that collide with planes, spheres, boxes, capsules
  and triangle meshes, and with themselves. A simulation on the CPU for what the game reads,
  and effects on the GPU (compute shaders) for many particles that are only seen. See
  [Physics](#physics)
- **Picking** on the GPU: the mesh under the mouse is found by drawing one pixel; an octree
  finds what has no mesh (lights, cameras)
- **Integrated editor** built with [Dear ImGui](https://github.com/ocornut/imgui)
  and [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo) for in-viewport
  object manipulation
- **Scene files**: a scene is saved and opened as readable JSON, by the names of the components and of their
  fields, which the static reflection of C++26 reads from the code. See [Docs/Serialization.md](Docs/Serialization.md)
- **Model loading** through [Assimp](https://github.com/assimp/assimp)
  — supports FBX, OBJ, glTF and many others
- **Texture loading** with [stb_image](https://github.com/nothings/stb)
- **Math** with [GLM](https://github.com/g-truc/glm), and the comparisons of floats with a tolerance under `Math/`
- **Windowing & input** through [GLFW](https://github.com/glfw/glfw)
- **Component library** covering cameras, lights, transforms, meshes, materials,
  physics objects and colliders
- **Benchmarks** for the frame with many moving objects, for the physics solver alone and for the scene files
- **GLSL shader pipeline**: the shaders are compiled to SPIR-V by `glslc` when the engine is built

## Project layout

```
.
├── Assets/               # Models, textures and other runtime assets
├── AssetStores/          # Owners of the meshes, materials and textures in use
├── Benchmarks/           # Measurements of the engine and of the physics (run in Release)
├── Camera/               # Camera factory
├── CMake/                # What a program needs beside its code, also for a game that has the engine in it
├── Components/           # ECS components (Camera, Lights, Transforms, ...)
├── Coordinates/          # Transforms and conversions
├── Core/                 # Engine core (application loop, lifecycle)
├── DataStructures/       # Generic containers and helpers
├── Docs/                 # The reasons, measurements and references behind the code
├── Editor/               # The editor: UI, and its own components, resources and systems
├── Events/               # Event types
├── Libs/                 # Third-party dependencies (git submodules)
├── Math/                 # Comparing floats with a tolerance
├── Physics/              # XPBD solvers (CPU and GPU), constraints, contacts, colliders
├── Platform/             # Platform / windowing abstraction
├── RenderingComponents/  # What the rendering systems share, on the GPU
├── Resources/            # Singletons of the scene (registry context)
├── Shaders/GlslShaders/  # GLSL vertex/fragment/geometry/compute shaders
├── Systems/              # ECS systems (rendering, input, ...)
├── Tests/                # Automated tests (GoogleTest)
├── Threading/            # The threads of the engine, and the loops that they share
├── .claude/skills/       # The decisions of the project and why (C++, ECS, performance, GPU, reviewing)
├── CMakeLists.txt
├── main.cpp              # The editor
└── PlayerMain.cpp        # The engine without the editor
```

## Architecture

[Docs/Architecture.md](Docs/Architecture.md) has the phases of the frame, the conventions and the measurements.

The systems are independent: none of them calls, includes or knows another one. They
communicate through components, one-frame event entities and resources (the registry
context), and each declares what it reads and writes in its header. Their order, and
the reason for it, is only in the pipeline: the phases of `Engine`, put in order by the
application (`EditorApplication` or `Game`).

- The engine (`VishengineCore`) does not know the editor (`VishengineEditor`), which has its own
  components, resources and systems. `Vishengine` is the editor, `VishenginePlayer` shows a scene
  without it.
- A game is a library of its own, in a project that has the engine as a submodule. The same systems run
  in its program and in its editor. See [Docs/Game.md](Docs/Game.md).
- The dispatcher is only for what is outside of the systems (window, editor). Events are
  always enqueued, and delivered at the sync point at the beginning of the frame.
- Transforms are created and changed only with `Core/TransformUtils.h`, so that no change goes
  unnoticed.
- Meshes, materials and textures are kept by the stores in `AssetStores/`. Components refer to
  them with handles, and an asset is released with the last component that refers to it.
- To destroy an entity during the frame, give it a `DeadTag`: it is destroyed, with its
  subtree, at the end of the frame.
- The registry signals only maintain invariants or fill reactive storages, see
  `Core/Reflection/RegistryBindings.h`.

`Tests/Unit/ArchitectureTests.cpp` checks the rules that can be checked on the sources, and
`Tests/Unit/SystemContractTests.cpp` that the systems access exactly what they declare.

## Requirements

- A C++26 compiler with static reflection: built and tested with GCC 16.2 (MinGW), which needs `-freflection` (set by CMake)
- [CMake](https://cmake.org/) **3.28** or newer
- A GPU with Vulkan 1.3 and up-to-date drivers
- The [Vulkan SDK](https://vulkan.lunarg.com/) (the compiler `glslc`, the headers and the validation layer). CMake finds it through
  `VULKAN_SDK`, or `VISHENGINE_VULKAN_SDK` for one that is only unpacked
- Git (with submodule support)

On Linux you will also need the usual GLFW build dependencies, e.g. on
Debian/Ubuntu:

```bash
sudo apt install build-essential cmake xorg-dev libvulkan-dev glslc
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

The executables are placed in `build/Vishengine/` (with `.exe` on Windows):

| Executable                    | What it is                                              |
| ----------------------------- | ------------------------------------------------------- |
| `Vishengine`                  | The editor                                              |
| `VishenginePlayer`            | The engine without the editor: it shows a scene         |
| `VishengineBenchmarks`        | How long a frame takes with many objects that move      |
| `VishenginePhysicsBenchmarks` | How long a step of the CPU physics solver takes, alone  |

The benchmarks are meant to be run in Release; the numbers they take as arguments are
described at the top of their sources in `Benchmarks/`.

Every build copies the compiled shaders (`Spirv/`), `Assets/` and the editor fonts next
to the executable (and, on Windows, the shared libraries it depends on), so the output folder can
be moved or shipped on its own. At runtime the engine looks for these resources
next to the executable first and falls back to the source tree it was built from.

## Running

From the project root:

```bash
./build/Vishengine/Vishengine
```

With no arguments the bundled default scene (`Assets/Default/DefaultScene.gltf`)
is loaded. A scene saved by the editor, or a model in any format supported by Assimp, can be
opened by passing its path:

```bash
./build/Vishengine/Vishengine path/to/level.scene
./build/Vishengine/Vishengine path/to/model.glb
```

If the file cannot be loaded the engine logs the reason and falls back to the
default scene. More models can be added at runtime by dragging them from the
Content Browser into the Scene panel, or by double-clicking them.

## Using the editor

The window is split into the **Hierarchy** (scene tree), the **Scene** viewport,
the **Inspector** (components of the selected entity, with the **Scene Settings** behind it), the **Console** (engine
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
| Save the scene                 | Ctrl + S, or *File > Save Scene As...*       |
| Open a scene                   | Double-click it in the Content Browser       |
| Add a model to the scene       | Drag it from the Content Browser to the Scene |
| Refer to an entity in a field  | Drag it from the Hierarchy to the field in the Inspector |
| Create an entity               | The **+** of the Hierarchy, or right click in it |

The same list is available in *Help > Controls*. *Debug > Profiler* shows CPU and
GPU timings, *Debug > Culling Debug View* shows the frustum culling results.

The scenes are saved in `Assets/Scenes`, and the player shows them from their first camera. The
entities whose meshes were made by code are saved without them.

The Hierarchy creates empty entities, lights, cameras, and physics objects: a rope, a cloth,
loose particles, and a floor, a sphere, a box or a capsule to collide with. The
toolbar runs, pauses and steps the simulation, and Stop puts the scene back as it was before; it
cannot be saved in the meantime. The **Scene Settings**, behind the Inspector, are the gravity, the
substeps, the friction and the restitution, and what a game registers of its own; they are saved with the
scene. *Debug > Physics Lines* draws the constraints, the contacts and the colliders.

## Physics

The physics is particle based, with XPBD and substeps, and written in the engine
(no physics library). An object is an entity with a `Rope`, `Cloth` or
`LooseParticles` component; its particles are not entities. Colliders are the
`PlaneCollider`, `SphereCollider`, `BoxCollider`, `CapsuleCollider` and
`MeshCollider` components, as large as their entities, and they may move.

- Constraints are colored: no two of a color move the same particle, so a color can
  be solved all at once, as the GPU does.
- Contacts are found with a sort and sweep between objects and a spatial hash between
  particles; a cloth can collide with itself.
- The fixed particles of an object (the end of a rope, the pins of a cloth) follow
  its entity.
- Objects are part of the simulation, on the CPU, which the game reads and which works
  without a GPU. The ones with a `PhysicsEffectTag` are effects: simulated on the GPU,
  they undergo the same colliders and push nothing, and never leave the GPU.
- Steps are fixed, and what is drawn is interpolated between the last two.

[Docs/Physics.md](Docs/Physics.md) explains every part, with the measurements and
the papers it comes from.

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
| `VishengineUnitTests`   | `unit`      | Engine logic, editor panels and the numbers in the shader sources. Needs neither a GPU nor a display |
| `VishengineGpuTests`    | `gpu`       | GPU resources, rendering (checks the pixels), physics on the GPU, window, whole editor and the whole application |

Run a single group with `ctest -L unit` or `ctest -L gpu`, or run the
executables under `build/Tests` directly (e.g. with `--gtest_filter=OctreeTest.*`).
The GPU tests run with the Vulkan validation layer, and a test fails if the layer says anything. Some of them briefly open
windows; they are skipped when there is no GPU that can run the engine, unless the environment variable
`VISHENGINE_REQUIRE_GPU` is set to `1`.

The code is checked with clang-tidy, configured in `.clang-tidy` (CLion reads it), and
has no warning.

A test named `DISABLED_*` documents a known bug: it describes the expected behavior
and fails until the bug is fixed, then the prefix is removed. There are none at the
moment.

## Dependencies

All third-party code is vendored as a submodule under `Libs/`:

| Library    | Purpose                          |
| ---------- | -------------------------------- |
| GLFW       | Windowing & input                |
| VMA        | Vulkan memory allocator          |
| GLM        | Math (vectors, matrices, quats)  |
| Assimp     | Model importing                  |
| EnTT       | Entity–component–system          |
| yyjson     | Reading and writing scene files  |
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
