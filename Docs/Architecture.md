# Architecture

The map of the project: what the big parts are, what each one does, and the rules that keep them apart. Start here. The
parts that need more have a page of their own:

| Page | Subject |
|---|---|
| [Rendering.md](Rendering.md) | from the scene to the image, and the layer over Vulkan |
| [Physics.md](Physics.md) | ropes, cloths and particles, on the CPU and on the GPU |
| [Reflection.md](Reflection.md) | how a component is described, for the editor and for the scene files |
| [Serialization.md](Serialization.md) | the scene files |
| [Editor.md](Editor.md) | the editor: how to use it, and how it is made |
| [Game.md](Game.md) | how to write a game on the engine |

## Overview

Vishengine is made for scenes with a very large number of simple things. It is built around an
**entity-component-system** (ECS), with [EnTT](https://github.com/skypjack/entt):

- an **entity** is a number that stands for a thing of the scene;
- a **component** is a plain struct with some data of an entity: its transform, its mesh, its rope;
- a **resource** is a plain struct of which the scene has only one: the time of the frame, the settings of the physics;
- a **system** does one job in every frame, on all the entities that have the components it needs.

The *registry* of EnTT holds the entities, the components and the resources: it is the scene. In each frame the systems
read and write it one after the other: first the ones of the game, then the simulation, then the ones that draw.

The code is in two libraries, and every program is a few lines over them:

| Target | What it is |
|---|---|
| `VishengineCore` | The engine: the scene, the simulation, the renderer. It knows neither the editor nor any game |
| `VishengineEditor` | The editor, over the engine |
| `Vishengine` | The program of the editor |
| `VishenginePlayer` | The engine without the editor: it shows and simulates a scene |
| a game | A library over `VishengineCore`, in a project of its own, with a program for the game and one for its editor |

## Where things are

From what stands on nothing to what stands on everything. A folder uses the ones above it, and the ones of its own
group.

**Foundations.** They know nothing of the scene.

| Folder | What it does |
|---|---|
| `Platform/` | Paths of the files, command line, environment, profiler |
| `Platform/Gpu/` | The GPU: device, commands, buffers, images, pipelines, window images. The only code that calls Vulkan |
| `Threading/` | The threads of the engine, and the loops that they share |
| `Math/`, `Coordinates/`, `DataStructures/` | Comparing floats, transforms, boxes, frustums, octree, spatial hash |
| `Shaders/` | The GLSL shaders, and the constants that they share with C++ |

**The scene.** Only data.

| Folder | What it does |
|---|---|
| `Components/` | The components |
| `Resources/` | The resources |
| `Events/` | What the window and the user ask of the application |
| `AssetStores/` | The meshes, the materials and the textures, which components refer to with handles |

**What works on the scene.**

| Folder | What it does |
|---|---|
| `Systems/` | The systems: transforms, physics, drawing |
| `Physics/` | The solvers of the particles, on the CPU and on the GPU. They do not know what an entity is |
| `RenderingComponents/` | The scene as the GPU has it, and what the systems that draw have in common |
| `Core/` | What makes and changes the scene: `Factories/`, `TransformUtils`, `ModelLoader`; `Physics/`, which ties the solvers to the entities; `Reflection/` and `Serialization/` |
| `Camera/` | Makes the cameras |
| `Debug/` | What only helps to look inside the engine: debug lines, culling view |

**The applications.**

| Folder | What it does |
|---|---|
| `Core/App/` | `Engine`, which has everything that any application needs; `Game`, which runs a scene or a game; `RenderPipeline`, the order of what is drawn |
| `Editor/` | The editor, with components, resources and systems of its own |
| `Tests/`, `Benchmarks/` | The tests, and the measurements to run in Release |

`Sandbox/Vulkan` and `Tools/` are not part of the engine: a small program to learn Vulkan with, and scripts that make
assets.

## A frame

`Engine` has the phases of a frame, and the application (`Game` or `EditorApplication`) calls them in order, with its
own systems between them:

| Phase | What happens |
|---|---|
| `Engine::BeginFrame` | The events are delivered; the input (`InputState`) and the time (`FrameTime`) of the frame are written |
| the systems of the application | The camera of the editor, then the systems of the game |
| `Engine::Simulate` | The physics moves what it simulates, the transforms in the world are computed, then what depends on them: lights, projections |
| `Engine::Render` | The views of the scene are drawn: see [Rendering.md](Rendering.md) |
| the interface | Only in the editor: the panels, over the images just drawn. What they change is used in the next frame |
| `Engine::EndFrame` | The entities marked with a `DeadTag` are destroyed, and the image is shown |

**The time.** The simulation makes steps that all have the same length, so that it goes the same at any frame rate:
`FrameTime::FixedSteps` says how many in this frame, which can be none. What is drawn is between the last two steps, so
the motion is smooth. `FrameTime::DeltaSeconds`, the real time, is for what is not simulated: the camera of the editor,
the interface. The pause and the speed are in `SimulationSettings`.

## How the parts work together

**Systems do not know each other.** A system never calls, includes or names another one. It writes a component or a
resource, and whoever needs it reads it later in the frame. So each can be read, tested and removed alone. The order is
in one place, the pipeline (`Engine::Simulate`, `RenderPipeline::Update`, `_tick` of the application), where a comment
beside each call says what it needs from the ones before.

**A system declares what it touches.** Its header has the lines `// reads:` and `// writes:` with the types, and a test
compares them with the code.

**A question is a resource too.** Who wants to know which mesh is under the cursor writes the request in `MeshPicking`,
and finds the answer there after the drawing.

**Events are for what is outside of the systems**: the window and the panels of the editor. They are always queued, and
delivered at the beginning of the next frame, never in the middle of one.

**A transform never skews.** A `Transform` is a scale along each axis, a rotation and a position. What is turned under a
parent with a non-uniform scale, which is not the same along every axis, goes where the parent takes it, but is scaled
along its own axes, not along the ones of the parent: the matrices would skew it. So a box stays a box for who draws it,
for the physics and for the editor.

**The signals of the registry only keep things in step.** Some objects must know at once that a component came, changed
or went: the counts of the assets in use, the copy of the scene on the GPU, the octree. They take note, and work in
their turn.

## Where each change is made

Some changes need something else to be done with them. Each of these is made in one place only:

| To change | Use | What it also does |
|---|---|---|
| a transform, or the parent of an entity | `TransformUtils` | marks the transform to compute, keeps parent and children in agreement |
| `Mesh`, `Material` | `registry.replace()` or `patch()` | the counts of the assets and the scene on the GPU are told |
| a rope, a cloth, loose particles, a collider | `PhysicsFactory`, `registry.replace()` | the physics makes the object again |
| a new light, camera, visible or simulated object | the factories (`Core/Factories/`, `CameraFactory`) | gives the entity every component that it needs |
| an entity to destroy during the frame | give it a `DeadTag` | it goes at the end of the frame, with its children |

Writing into a `Mesh` or a `Rope` in place changes nothing on the screen: nobody is told.

## Assets

A component refers to a mesh, a material or a texture with a `Handle`, an index with a generation: a handle to something
that was removed is recognized. The store that owns the asset counts the components that refer to it, and releases it
with the last one. A game that makes objects from time to time keeps their asset alive between one and the next with
`HeldMesh` or `HeldMaterial`.

Models are read by `ModelLoader`, through Assimp: each node with meshes becomes an entity, and a mesh that is used many
times is loaded once.

A node of a model can also be skewed or mirrored, which no transform does. Then its entity is where the file puts it, and
the skew goes into the vertices of its meshes (`DecomposedMatrix`).

## The rules that are tested

Tests that read the sources (`Tests/Unit/ArchitectureTests.cpp`, `SystemContractTests.cpp`, `CodeStyleTests.cpp`) fail
when one of these is broken:

- systems do not know each other, nor the interface, nor the pipeline; they do not send events and have no hidden state;
- the engine does not know the editor, and only what puts the frame in order (`Core/App/`) knows the debug code;
- only `Platform/Gpu/` calls Vulkan, and `Platform/` does not know the engine;
- components and resources are only data;
- the solvers do not know the scene, and the simulation does not know the effects;
- the panels do not know the systems.

The style of the code, with the reason of each choice, is in `.claude/skills/cpp-modern-ecs/SKILL.md`; what was decided
about the ECS is in `.claude/skills/entt-ecs-architecture/SKILL.md`.

## Adding something

- **A component**: a struct in `Components/`. To have it in the inspector and in the scene files, register it: see
  [Reflection.md](Reflection.md).
- **A system**: a header in `Systems/` with its `reads` and `writes`, and one call in the pipeline, with the reason of
  its place. A free function in a namespace is enough when it keeps nothing from a frame to the next.
- **A shader**: see [Rendering.md](Rendering.md).
- **A panel**: see [Editor.md](Editor.md).

Before adding a system or a component, check that a function or a resource is not enough: what exists once is a
resource, and what one system alone needs is a private member of it.
