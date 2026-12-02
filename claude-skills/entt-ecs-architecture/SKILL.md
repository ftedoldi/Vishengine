---
name: entt-ecs-architecture
description: Use it when writing, designing or refactoring C++ code with EnTT in Vishengine. It says when to use ECS and when not to, and the rules for components, independent systems, pipeline, resources, assets and the lifecycle of entities.
---

# ECS architecture with EnTT

The goal is simple, correct and fast code, in which systems do not depend on each other. ECS is a means: **the right solution is the simplest one that keeps the systems independent.** If a rule of this skill costs more than it gives, say so before applying it.

Version in the project: EnTT 4.0 (`Libs/entt/src/entt/config/version.h`). Check the actual header before using less common APIs: never make up a signature. For performance see `entt-ecs-performance`, for reviews see `entt-ecs-review`, for the C++ itself (ownership, const, types, errors) see `cpp-modern-ecs`.

This skill is kept up to date with what is decided while working on the project: when a discussion changes a rule, change it here too.

## First question: is ECS needed at all?

Decide here, **before** creating a component or a system:

| What you have to represent | Use | Example |
|---|---|---|
| It has an identity, or there are many in the scene: somebody looks it up, changes it, links it to something | entities + components | nodes, meshes, lights, cameras |
| There is at most one, and several systems use it | resource in `ctx()` | `InputState`, `PendingSelection`, `MeshPicking` |
| There is at most one, and a single system uses it | private member of the system | the captured buttons of `EditorCameraMoveSystem` |
| Work to do: it is produced and consumed, and nobody looks for it afterwards | list in a resource, emptied by its consumer | `DebugLines` |
| What happened in this frame | list in a resource, written from scratch by its producer | `TransformChanges`, `InputState::MouseButtonEvents` |
| A question waiting for an answer, one at a time | resource with the request and the result | `MeshPicking` |
| Several questions at the same time, today and not "maybe one day" | entity with the request, then the answer on the same entity | none at the moment |
| A GPU object, a cache, an external library | plain class | `GpuScene`, `LineDrawer`, `MeshStore` |
| A computation on a few values, or a derived value that is cheap | free function | `CoordUtils::GetPitchYaw`, `RenderPasses::GetCullingFrustum` |

**Signs of abuse.** When you see one, go back to the table:
- "Destroy the previous one, create the new one": there is only one, so it is a resource.
- A component that a single system writes and a single system reads, always on a single entity. Also when it is the same system: `AspectRatio` was only a step of computing `Projection`.
- A derived component that others compute again by themselves: `ViewFrustum` had one reader, while the culling had its own.
- An event that nobody listens to.
- A system of one line, or one that only exists to empty the queue of another.
- An entity created only to have a place for a value.
- More new types than lines of new logic.
- Debug features and tools that need components, systems and pipeline steps.

A real example. The debug ray was `PickingRay` + `PickingRaySystem` + `DebugLine` + `PickingRayLine`. Now it is:

```cpp
debugLines->Add(start, end, color, 5.f);   // the caller chooses the duration; whoever draws the lines removes the expired ones
```

## Non-negotiable principles

1. **A system does not call, include or know another system**, not even disguised as a `std::function`, a pointer or a `trigger`.
2. **The execution order is only in the pipeline.**
3. **Components are only data.** No logic, virtual functions, inheritance, pointers to the registry or to other components.
4. **One source of truth, and one writer** for every derived value.
5. **Entities are referred to by id, and validated** with `registry.valid(e)` (or `storage.contains(e)`).
6. **Destroying entities during the frame is deferred** (`DeadTag`).
7. **The engine does not know the editor.**

## When a new system is needed

Only if all of these hold:
- it works on many entities, or it is a step of the frame with its own order dependencies;
- it has its own contract: it reads and writes other data than an existing system;
- keeping it apart avoids a real coupling.

Otherwise it is a function, or a line in the pipeline or in the system that already does that work. Nobody needs a system that empties lists: work to do is emptied by its consumer, what happened in the frame is written from scratch by its producer (so several systems can read it, and it does not grow if one of them does not run).

## Components

- Small aggregate `struct`s. One component = one concept and **one writer**: a component written by three systems is three components (see `Camera` / `Projection` / `FlySpeed`).
- The settings of the user and the derived values are in different components.
- Tags (empty structs) for rare or stable states.
- References to other entities with `entt::entity` (empty: `entt::null`).
- **Assets with handles**, never pointers or `shared_ptr`: `struct Mesh { Handle<MeshAsset> Value; };` (see "Assets").
- At most pure methods that read their own fields.

## Systems

The standard form in the project is a free function in a namespace, one file for each system.

```cpp
// Systems/CameraProjectionSystem.h
// Keeps the projection of the cameras in sync with their settings and with the size of the viewport they render into.
// reads: Camera, RenderTarget, ViewportSizes (resource)
// writes: Projection
namespace CameraProjectionSystem {

void Update(entt::registry& registry);

}
```

- A class is fine if it has a justified **private** state: GPU objects, scratch memory, a thread pool, what only that system remembers between frames.
- Injecting shared resources (GPU classes, `ThreadPool`) is fine; injecting a system is not.
- `const` in views and in `find`/`get` for everything that is only read. A system or a helper that only reads takes `const entt::registry&`: the signature then says that it changes nothing in the world (`ShadowPassSystem`, `ScenePassSystem`, `FramebufferSystem`, `RenderPasses::ForEach`).
- It must work with no entities and without its optional resources (`ctx().find`).
- Forbidden: mutable `static`s, global singletons, relying on the OpenGL state left by another system.

**Checked contract.** `Tests/Unit/SystemContractTests.cpp` compares the comments with the code: an undeclared access fails, and so does a declaration that is no longer true.
- Format: `// reads:` and `// writes:` lines, types separated by commas, notes in parentheses that are not nested, continued with `//         `.
- A type that is read and written can be listed only among the `writes`.
- Functions that receive the registry must be described in `KnownHelpers`.
- Destroyed entities are not checked: say it in the description.

## Communication

Choose the simplest one that is enough:

1. **State component or tag**, if the data belongs to entities of the scene (`WorldTransform`, `SelectedTag`).
2. **Resource in `ctx()`**, if it is unique (`ViewportSizes`) or a list (`TransformChanges`, `DebugLines`).
3. **Request/answer entity**, only if there are several askers at the same time; with one, a resource (`MeshPicking`). The id of the entity links the question to its answer; destroying it cancels the question.
4. **`entt::dispatcher`**, only at the boundaries (window, editor): always `enqueue`, delivered with `update()` at the sync point. Never in systems, never `trigger`.
5. **Registry signals**, only for invariants and external mirrors (octree, GpuScene, counting the assets). Documented in `Core/RegistryBindings.h`. Listeners only do bookkeeping: the real work waits for its turn.

**Reactive storage** (EnTT 4: `registry.storage<entt::reactive>(id)`) suits "what appeared since the last update". It does not suit:
- events on many entities in every frame: measured 0.26 ms against 0.02 ms of a list, with 50,000 entities;
- destruction: the entity may leave the storage before you read it.

## Pipeline

The phases are in `Core/Engine` (`BeginFrame`, `Simulate`, `Render`, `EndFrame`) and in `Core/RenderPipeline`. The application (`EditorApplication`, `Game`) puts them in order and adds its own steps. Every order dependency is a comment there:

```cpp
// After Transform: WorldTransform of the camera and of the lights. writes: ViewTransform and Projection of the lights
{ PROFILE_SCOPE("Directional Light"); DirectionalLightSystem::Update(_registry); }
```

The order of a frame, and where each kind of code goes:

| Phase | Who | What |
|---|---|---|
| `BeginFrame` | engine | events, input, time (`FrameTime`) |
| logic of the application | `Game`, `EditorApplication` | its own systems: input of the editor, rules of a game, forces and objects to add to the simulation |
| `Simulate` | engine | first the physics, `FixedSteps` times, which writes the poses of its bodies with `TransformUtils::SetRelativeTransforms` (interpolated with `FixedStepAlpha`); then `Transform`, which propagates them, and what needs the world transforms |
| after `Simulate` | application | what reads the world transforms, e.g. `SpatialSystem` in the editor |
| `Render`, `EndFrame` | engine | drawing, destroying the dead entities |

The physics is a system of the engine, not of the application: every application simulates the same way, and the editor only pauses it (`SimulationSettings`). A game is an application like `Game` that puts the phases in order with its own systems; its objects are made from code with `MeshShapes`, `MeshNodeFactory` and the held assets.

- `BeginFrame` is the sync point: it delivers the events, and takes a snapshot of input and time. Entities may be created here.
- Time: what simulates (the physics) makes `FrameTime::FixedSteps` steps of `FixedStepSeconds`, never one step of `DeltaSeconds`: the same simulated time is the same steps at any frame rate. `DeltaSeconds` (real, at most 0.25 s) is for what follows the real time: camera, user interface, how long a debug line lasts. Pause and speed are in `SimulationSettings`; the accumulator is private to `FrameClock`, which is given the time instead of reading a global clock, so that the tests drive it.
- GLFW callbacks only enqueue.
- Trivial steps do not have to be systems: `RenderPipeline` calls `GpuScene::Update()`, which is a class, directly.

## Physics

- XPBD with substeps, written here (`Physics/`). The solver (`ParticleSolver`) is a plain class: the particles are rows of flat arrays (one array for each property, `uint32_t` indices), not entities, and a test forbids it to include EnTT or the scene. The objects of the scene that are made of particles are the entities, and keep the indices of theirs.
- Velocities: `v += corrections / substep`, not `(x - previous) / substep`. The same in theory, but subtracting two nearly equal float positions and dividing by a substep of a millisecond made the momentum drift by 0.1% in 3 seconds.
- In the scene: an object made of particles is an entity with a description (`Rope`, `LooseParticles`, made with `PhysicsFactory`), and `PhysicsSystem`, which keeps the solver as a private member, adds its `ParticleBody` (the ranges of its particles and constraints; a test forbids anyone else to). The ranges of a destroyed entity are collected by a registry binding and freed in the next update. Removed objects give their ranges to the next ones: the indices of the others never change.
- The physics runs before `TransformSystem`, so the `WorldTransform` it would read is a frame old: it finds where entities are with `TransformUtils::ComputeWorldTransform()`, which walks up the relative transforms.
- A fixed particle that follows an object moves a part in each substep (`MoveFixedParticle`), so what it holds gets its motion; put there at once, it is jerked and stopped. Pulling a rope by 5 m in a step is 300 m/s: it flies, as a real one would.
- Positions are floats relative to the origin of the solver (`PhysicsSettings::Origin`): precise within about 100 m of it (measured, 10 cm/s for 10 s: 0.7% off at 100 m, 10% at 1 km, stuck at 10 km, because the substeps make the increments tiny). Doubles were not chosen: the GPU is slow with them, and the renderer is in floats anyway.
- What is drawn is between the last two steps, with `FrameTime::FixedStepAlpha`.
- Contacts: each particle that collides is a sphere (`ParticleCollision::Radius`). The pairs that may touch are found once for each step, with a `SpatialHash` (a uniform grid hashed into a table, rebuilt with a counting sort) and a margin of how far the particles can go in the step; the substeps only check those pairs. The particles of one object do not collide with each other (the segments of a rope overlap), unless it says so (`WithEachOther`, loose particles).
- After the velocities of a substep, the contacts that pushed set the velocity along their normal: the impact speed times the restitution, or what it already was if they were going apart. Without it, two particles that start 4 cm into each other fly apart at 24 m/s (the push divided by the substep). Impacts slower than what the gravity adds in two substeps do not bounce, or a particle at rest would jitter.
- Colliders are components that do not know the solver (`PlaneCollider`): the system turns them into planes of the solver at every frame, where their entities are.
- Every property is tested against the physics it stands for: free fall, the length of a rod, the period of a spring (2 pi sqrt(m compliance)), the momentum, the extension of a hanging spring (m g compliance) whatever the substeps and the step, the height of a bounce (restitution squared), and that a falling pile never gains energy.

## Engine and editor

- `VishengineCore` does not include `Editor/` nor ImGui. `VishengineEditor` has its own components, resources and systems in `Editor/`.
- Panels do not know systems: they write components and resources. They run after the systems, so what they change is used in the next frame.
- If the renderer needs something of the editor, generalize the data (`DebugLines`, `CullingViewpoint`) instead of importing the editor type.
- What only the editor queries is kept up to date only by the editor, even when its code is in the engine: `EditorApplication` runs `SpatialSystem` (octree and world boxes, for picking), `Engine` and `Game` do not. A game with 100,000 moving objects saved 3 ms per frame.

## One place for delicate changes

If a change requires remembering something else (a flag, a signal), make it go through a single function, and let a test forbid the rest:
- transforms: only with `TransformUtils`, which sets `TransformDirtyFlag`; `SetRelativeTransforms` for many entities at once (the physics);
- `Mesh` and `Material`: only with `replace()`/`patch()`, otherwise the reference counts and GpuScene do not notice;
- archetypes: only in the factories (`LightFactory`, `CameraFactory`, `RenderTargetFactory`, `MeshNodeFactory`). The importers use them too: `ModelLoader` makes its nodes with `MeshNodeFactory`, so a model and a scene made from code cannot differ.

Before adding a state, check whether it already exists. Mistakes already made here: the direction of the light written in `WorldTransform` (derived), the orientation of the camera stored three times.

## Assets

- The stores are in `AssetStores/` (`SlotMap`): components hold a `Handle<T>` = index + generation. The generation recognizes the handles to removed things; the index stays small, and the GPU needs it.
- An asset is released with the last component that refers to it (`ComponentReferences`). To keep one for later, e.g. the mesh of the objects that a game makes from time to time, hold it with `HeldMesh` / `HeldMaterial` (`AssetHolder`): a member declared after the `Engine`, so that it goes before the stores.
- Do not put them in `ctx()`: the registry outlives the OpenGL context.
- Avoid enums shared by engine and editor: use handles, or named fields.

## Resources in `ctx()`

- Create them at initialization; in systems use `find<const T>()`, or `get` if they are guaranteed.
- Careful: `emplace` can move the small resources. Call it **before** taking pointers to other ones.

## Lifecycle

- During a view: changing or destroying the current entity is fine; adding or removing the iterated types on other entities is not.
- `DeadTag` + destruction of the subtree at the end of the frame. Meshes and children follow the node.
- Before using a stored entity: `valid()`. In a hot loop, `storage.contains(e)` checks the version too.

## Tests

- GoogleTest, in `Tests/Unit` (no GPU) and `Tests/OpenGL`. Also test: no entities, missing resources, an entity destroyed before it is used, several events in the same frame.
- `Tests/Unit/ArchitectureTests.cpp` checks the rules on the sources: add one when you introduce a new constraint, and break it on purpose to see that it is noticed.
- Commit only if the build and the tests actually pass.

## Checklist

- [ ] I answered "is ECS needed at all?", and the number of new types is the minimum.
- [ ] No system includes or calls another system; no global state.
- [ ] Every derived value has one writer; nothing is duplicated.
- [ ] `reads:`/`writes:` are true; `const` where I only read.
- [ ] The order, and its reason, is in the pipeline.
- [ ] Stored entities are validated; destruction is deferred.
- [ ] It is clear who empties, or writes from scratch, each list.
- [ ] There is a test and, if it is about performance, a number before and after.
