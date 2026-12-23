# Architecture

How the ECS of the engine is put together today: the frame, who does what in it, the conventions that the tests check, and what was measured
of EnTT here. The decisions behind it, without names, are in `.claude/skills/entt-ecs-architecture`; the physics is in `Docs/Physics.md`, the
GPU in `Docs/Vulkan.md`.

## The frame

The phases are in `Engine` (`BeginFrame`, `Simulate`, `Render`, `EndFrame`) and in `RenderPipeline`. The application (`EditorApplication`, `Game`)
puts them in order and adds its own steps. Every dependency in that order is a comment beside the call, and nowhere else.

| Phase | Who | What |
|---|---|---|
| `BeginFrame` | engine | events, input, time (`FrameTime`): the one point where events are delivered |
| logic of the application | `Game`, `EditorApplication` | its own systems: input of the editor, then the ones of the game (`GameLogic`), which are the same in both. See [Game.md](Game.md) |
| `Simulate` | engine | the physics, `FixedSteps` times: the simulation, then the effects, which read its colliders; then what turns their result into what is drawn (`ClothMeshSystem`); then the world transforms, and what needs them (lights, projections) |
| after `Simulate` | application | what reads the world transforms, as `SpatialSystem` in the editor |
| `Render` | engine | `FramebufferSystem`, the scene on the GPU, the shadow pass, the scene pass, then the debug layers (`DebugPipeline`, see `Docs/Debug.md`) and the picking |
| `EndFrame` | engine | destroys the dead entities, shows the frame |

- **Time.** What simulates makes `FrameTime::FixedSteps` steps of `FixedStepSeconds`: the same simulated time is the same steps at any frame rate.
  `DeltaSeconds` (real, at most 0.25 s) is for the camera, the interface and how long a debug line lasts. What is drawn is between the last two
  steps (`FixedStepAlpha`). Pause and speed are in `SimulationSettings`. `FrameClock` is given the time instead of reading a clock, so that the
  tests drive it.
- **The physics runs before `TransformSystem`**, so the `WorldTransform` it could read is a frame old: it finds where the entities are with
  `TransformUtils::ComputeWorldTransform()`, which walks up the relative transforms.
- **The panels of the editor run after the systems**: what they change is used in the next frame.
- The octree and the world boxes, for picking, are kept up to date by `EditorApplication` only: a game with 100,000 moving objects saved 3 ms
  per frame.

## The contract of a system

A system says in its header what it reads and writes, and `Tests/Unit/SystemContractTests.cpp` compares it with the code: an access that is not
declared fails, and so does a declaration that is no longer true.

- `// reads:` and `// writes:` lines, types separated by commas, notes in parentheses that are not nested, continued with `//         `.
- A type that is read and written may be listed only among the `writes`.
- A function that receives the registry is described in `KnownHelpers`, in the test.
- Destroyed entities are not checked: the description says it.

## The single places for delicate changes

| Change | Only through | Because |
|---|---|---|
| a transform | `TransformUtils` (`SetRelativeTransforms` for many at once) | it sets `TransformDirtyFlag` |
| `Mesh`, `Material` | `replace()` / `patch()` | the counts of the assets and `GpuScene` listen |
| the description of an object made of particles | `PhysicsFactory`, `replace()` / `patch()` | the object is made again from it |
| the parent of an entity | `TransformUtils::SetParent` | it writes the two sides of the hierarchy, and refuses a circle |
| what an object of the scene is made of | the factories, which `ModelLoader` uses too | a model and a scene made from code cannot differ |

Mistakes made before these existed: the direction of the light written in the world transform, which is derived; the orientation of the camera
stored three times.

The signals of the registry that keep something outside in step are listed in `Core/Reflection/RegistryBindings.cpp`.

## Scenes

A scene is saved as the registered components of its entities, by name, in a `.scene` file (`Core/Serialization/`, `Engine::SaveScene` and
`Engine::OpenScene`). What the systems compute is not saved, the meshes of a model are read again from it, and what has a `NotSavedTag` is of
the application, not of the scene. See [Serialization.md](Serialization.md), and [Reflection.md](Reflection.md) for the registration.

## Assets

- Components hold a `Handle<T>`: an index and a generation. The generation recognizes the handle of what was removed; the index stays small, and
  the GPU needs it.
- An asset is released with the last component that refers to it (`ComponentReferences`). What a game makes from time to time is held with
  `HeldMesh` / `HeldMaterial`, members declared after the `Engine`, so that they go before the stores.
- The stores are not in the registry context: the registry outlives the device.
- A mesh that changes shape keeps its place in the shared buffers (`MeshStore::Update`: new positions, normals and bounds). `GpuScene` has a copy
  of the bounds for the culling, compares `MeshStore::GetBoundsVersion()` at every update, and sends them again when it changed.
- A surface seen from both sides has `MaterialAsset::IsTwoSided`, as `doubleSided` in glTF: its back faces are drawn, and the fragment shader
  turns their normal. `GpuScene` puts those batches last, so that the culling changes once in a pass. The inspector does not show it.
- `registry.ctx().emplace` may move the small resources: call it before taking pointers to others.

## Measured

Release, GCC, 50,000 moving entities unless noted, all before 2026-12-10, with OpenGL and on another computer (RX 9070 XT). Nothing was measured
again since the engine draws with Vulkan: do it before deciding on one of these.

| Test | Result |
|---|---|
| Owning group of the transforms and the hierarchy in `TransformSystem` | no gain, up to 15% worse in scattered order: views stay |
| Reactive storage on every movement | 0.26 ms, against 0.02 of a list |
| Scattered access instead of the order of the storage | about 65% more |
| `patch()` of the meshes, on one thread | about 25% of `TransformSystem` with 8 threads |
| Validating with `storage.contains()` in the hot loop | 0.01 to 0.04 ms |
| EnTT, from a snapshot before 3.14 to 4.0 | no difference |
| Writing 100,000 poses: one by one, `SetRelativeTransforms`, only the pose without the flag | 1.50, 0.93, 0.59 ms. `storage.insert()` of the flags is not faster than one by one |
| Telling `GpuScene` what moved with a list instead of `patch()` on each mesh | 0.06 to 0.1 ms less at 100,000: the work only moves. Not done |
| One entity for the objects with one mesh, without the mesh entity | no difference in the frame at 100,000. Not done: a second shape of object for every system and panel |
| `VishengineBenchmarks`, 100,000 cubes that all move, for each object and frame | about 50 ns, linear from 10,000: the pose 15 (mostly inserting the flag), `TransformSystem` 12, the octree 13 (22 when they change cell), `GpuScene` 5 |

Notes on measuring:

- `VishengineBenchmarks` makes a large scene from code and runs the frame of `Game`: run it in Release before and after a change on the path of
  the objects that move. A `std::sin` of a large argument for each object once cost more than writing its pose: check that a benchmark
  measures the engine.
- The wait for the display shows up in whatever first waits for the GPU. Measured on 2026-12-04 with OpenGL, one cloth and the debug lines on: `Physics`, which
  then read the particles back, showed 9 to 12 ms with VSync and 0.1 without; with a wait put before it, the time was all in the wait. VSync is in
  `DisplaySettings`, and the editor starts with it off.
