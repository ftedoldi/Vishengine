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
| What happened in this frame | list in a resource, written from scratch by its producer | `TransformChanges`, `InputState::MouseButtonEvents`, `ClothShapes` (where the physics says the cloths are drawn) |
| A question waiting for an answer, one at a time | resource with the request and the result | `MeshPicking` |
| Several questions at the same time, today and not "maybe one day" | entity with the request, then the answer on the same entity | none at the moment |
| A GPU object, a cache, an external library | plain class | `GpuScene`, `LineDrawer`, `MeshStore`, `GpuParticleSolver`, `ClothVertexWriter` |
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
| `Simulate` | engine | first the physics, `FixedSteps` times, which writes the poses of its bodies with `TransformUtils::SetRelativeTransforms` (interpolated with `FixedStepAlpha`); then what turns the result of the physics into what is drawn (`ClothMeshSystem`); then `Transform`, which propagates the poses, and what needs the world transforms |
| after `Simulate` | application | what reads the world transforms, e.g. `SpatialSystem` in the editor |
| `Render`, `EndFrame` | engine | drawing, destroying the dead entities |

The physics is a system of the engine, not of the application: every application simulates the same way, and the editor only pauses it (`SimulationSettings`). A game is an application like `Game` that puts the phases in order with its own systems; its objects are made from code with `MeshShapes`, `MeshNodeFactory` and the held assets.

- `BeginFrame` is the sync point: it delivers the events, and takes a snapshot of input and time. Entities may be created here.
- Time: what simulates (the physics) makes `FrameTime::FixedSteps` steps of `FixedStepSeconds`, never one step of `DeltaSeconds`: the same simulated time is the same steps at any frame rate. `DeltaSeconds` (real, at most 0.25 s) is for what follows the real time: camera, user interface, how long a debug line lasts. Pause and speed are in `SimulationSettings`; the accumulator is private to `FrameClock`, which is given the time instead of reading a global clock, so that the tests drive it.
- GLFW callbacks only enqueue.
- Trivial steps do not have to be systems: `RenderPipeline` calls `GpuScene::Update()`, which is a class, directly.

## Physics

- XPBD with substeps, written here (`Physics/`). The solver (`ParticleSolver`) is a plain class: the particles are rows of flat arrays (one array for each property, `uint32_t` indices), not entities, and a test forbids it to include EnTT or the scene. The objects of the scene that are made of particles are the entities, and keep the indices of theirs.
- Two solvers with the same interface. `ParticleSolver`, on the CPU, and `GpuParticleSolver`, which runs the same substeps in compute shaders (`ParticleAnchors`, `ParticleIntegrate`, `ParticleConstraints`, `ParticleVelocities`.glsl) on particles and constraints kept in buffers of the GPU. Both have the planes and the contacts between particles, which they solve in different ways (see "Contacts on the GPU" below). What the two share is not written twice: `ColoredConstraints` (the constraints, their colors, the copy sorted by color), `MovingPlanes` (the planes on their way during a step, and the speed of their surface), and the constants of the contacts (`ParticleSolver::LeavingSubsteps`, `RestingSubsteps`, `SamePlaceDistance`). The solver on the GPU is tested against the one on the CPU, which is tested against the physics: the same scene on both, and the particles within 1e-4 m (measured: 2.7e-5 at most, 40 m from the origin). The two round differently and the motion makes the difference grow (1.5e-6 m after 10 steps of a hanging cloth, 1e-4 after 60): compare for a short time, a long comparison fails without any bug. What several particles do when they touch each other is not compared, because the two solve it differently: on the GPU it is tested against the physics on its own (a pile at rest, a column, the momentum, the energy), and only a contact of two particles alone, which is the same on both, against the CPU.
- A step on the GPU is substeps x (colors + 2) dispatches, one more for each substep when fixed particles move, however many the objects are (substeps x (colors + 4) when any two particles can touch, and 2 more for the step when there are objects that collide); the constraints of the serial color are a dispatch each. It does not wait for the GPU. The CPU keeps a mirror of the positions: the fixed particles are always where they are, the others where they were when they were last read back (`ReadPositions`, which waits for the GPU and is counted by `GetReadCount`). At the start of every step, also of one that moves nothing, the solver copies the positions into a second buffer on the GPU: where the particles were before the last step, for who draws them between the two (`GetPositionBuffer`, `GetPreviousPositionBuffer`, and `ReadPreviousPositions` for the CPU).
- Velocities: `v += corrections / substep`, not `(x - previous) / substep`. The same in theory, but subtracting two nearly equal float positions and dividing by a substep of a millisecond made the momentum drift by 0.1% in 3 seconds.
- In the scene: an object made of particles is an entity with a description (`Rope`, `Cloth`, `LooseParticles`, made with `PhysicsFactory`), and `PhysicsSystem`, which keeps the solver on the CPU as a private member and is given the one on the GPU by `Engine` (a shared GPU class, injected as a pointer that may be null: without it, as in the unit tests, everything is on the CPU), adds its `ParticleBody` (the ranges of its particles and constraints, and `IsOnGpu`, which says in which solver they are: the ranges of one mean nothing in the other; a test forbids anyone else to). All the objects go to the solver on the GPU when there is one, and to the one on the CPU otherwise: all in the same one, because the particles of a solver do not touch the ones of the other (when only the ropes and the cloths were on the GPU, a cloth went through the loose spheres). The planes are given to both, which make the same steps, so they are the same in both. What the system remembers of the objects (anchors, bodies to free) is kept once for each solver, and the code that uses a solver is a template on it. The positions before the last step are kept by the system for the solver on the CPU, and by the solver itself, in a buffer, for the one on the GPU. The ranges of a destroyed entity are collected by a registry binding and freed in the next update. Removed objects give their ranges to the next ones: the indices of the others never change.
- An object is described in the space of its entity, in meters (the scale of the entity is not used), and its fixed particles are its anchors: the system remembers where each is in that space when it makes the object, and moves it there in every step. The description is read when the object is made, and again when it is replaced: `PhysicsSystem` listens to `on_update` and `on_destroy` of `Rope`, `Cloth` and `LooseParticles` (bookkeeping: it remembers the entity), and in its next update takes the `ParticleBody` away, which frees the particles, and makes the object again from the new description, at rest where its entity is, or not at all if the description went. So a description is changed with `PhysicsFactory::Add...` on the same entity, or `registry.replace()`/`patch()`: writing into the component does nothing, as for `Mesh` and `Material`. The inspector of the editor does it at every change of a field, so the object is seen made again while a value is dragged. Nothing of the particles of the GPU comes back to the CPU in a frame: the cloths are drawn from `ClothShapes`, and the debug lines of the particles from `ParticleLines`, a resource that names the buffers of the solver (positions, radii, all the constraints) for `DebugPassSystem`, whose `ParticleLineDrawer` finds the ends of the lines in a vertex shader from the number of each vertex. The lines of the planes and of the solids, and of the particles of the solver on the CPU, are in `DebugLines` as before. A test that wants the lines of the GPU scene rebuilds them from those buffers (`GpuLines()` of `GpuPhysicsSystemTests.cpp`). `ClothMeshSystem` follows: the mesh of a cloth goes when its `Cloth` does, and is made again when the cloth comes back with other squares (`MeshNodeFactory::RemoveMeshes`). The colliders are read at every frame: their components are written directly. A test checks that the anchors of a destroyed object do not hold the particles that take their places.
- A cloth that is across itself stays so (only its particles collide, and two of them are kept apart on whichever side of each other they are), so it is kept from getting there: read `ParticleSolver.h` before touching any of the three ways. (1) Its particles go no further than `ParticleSolver::SelfTravelShare` (0.2) of the distance they are kept at in a substep: their velocity is cut when a substep begins (M. Mueller, Ten Minute Physics 15: `maxVelocity = 0.2 * thickness / dt`). (2) Its anchors must not go faster than that either, or they pull it through itself by its threads: what its entity did since the last step, beyond a quarter of what the particles may do (`HeldTravelShare`, measured), carries the object as a whole with `CarryParticles` before the anchors are moved (`PhysicsSystem::_carryHeld`). An entity that jumps, or was moved while the simulation was paused, takes its cloth with it as it is. This is the teleport of the cloths of NvCloth and Unreal (transform the particles and their velocities, keep the state); the measure of what is carried, tied to the speed limit, is ours. (3) Out of a collider it is in, e.g. carried under a floor, it comes as fast as it may go and no faster (the largest speed at which an overlap is left, "Small Steps in Physics Simulation", eq. 10): taken out at once, all its rows land on the same line. Measured with the disabled tests `*ClothThroughItself*` of `GpuPhysicsSystemTests.cpp` (run them after any change to the contacts): before, a cloth dragged at 12 to 48 m/s went through itself 7 to 19,000 times and one whose entity jumped about 1000, and stayed knotted; now none, in the nine scenes, on both solvers. The price: such a cloth falls no faster than 12 m/s (10 cm squares, 10 substeps), and one held by something fast swings less than it should. None of the sources read unties a cloth that is across itself. A rope can be kept out of itself the same way (`Rope::CollidesWithItself`, off by default: its particles are then kept a segment apart, and the end of a rope that whips is slowed by the same limit): measured on a rope that heaps up on the floor, 0.79 of a segment at the least on the CPU and 0.53 on the GPU, against 0.00. (4) The anchors of an object that collides do not go into a collider (`PhysicsSystem::_moveAnchors`, `_findWayOut`): they are fixed particles, which nothing stops, while the rest of the object is stopped, and what links them pulled it through the floor, all to one place (a cloth whose entity was taken a meter under the floor and back with the gizmo went through itself 237 times and stayed knotted; now 4, none real). They stop where the nearest of them is out of the collider, all moved by the same so that they stay as far from each other as they are, as if the entity was there, and the carrying of (2) counts from there. So the anchors of an entity that is in a collider are not where it is until it comes out; the ones of an object that does not collide (radius 0) go anywhere. No engine that was read does this: Unreal, Vellum and Obi have hard pins that the user keeps out of the colliders, or soft ones (a constraint to the target with a compliance, so that the collider wins and the pin stretches), and raw NvCloth lets the colliders move the fixed particles. Soft pins are the known alternative if this one shows limits.
- A cloth is a grid of particles with three kinds of distance constraints: the sides of the squares (the threads: compliance 0), their diagonals (shear: without them it is a net) and the second next particle along rows and columns (bending). Its particles do not collide with each other as spheres of its thickness, which are far smaller than its squares and would not meet. It is kept out of itself another way (`Cloth::CollidesWithItself`, on unless told otherwise; `ParticleCollision::SelfDistance` in the solvers): two particles of the cloth are kept as far from each other as the shorter side of its squares, unless they are that close when it is at rest, where the solver remembers they were when they were added. Those, the ones next to each other on a thread, are left to their constraints: kept apart too (at the distance they are at rest, which is what is usually done), the contacts undid in every substep what the constraints had done, the folds of a cloth that lies on the floor never came to rest (between 0.6 and 0.96 of the distance on the CPU) and a step cost twice as much. The price of the whole thing: the cloth is as thick as its squares are large where it folds (10 cm for the default one), much more than where it lies on something else, because only the particles collide and a particle that came closer would go through the square that four others make. And its particles look around them in every substep, whatever is near: see the measures in `entt-ecs-performance`.
- A rigid constraint is solved once in each substep, so under a force it stays stretched by about what that force moves one particle in a substep (force x substep squared / mass of the particle): the lighter the particles and the fewer the threads that carry the load, the more. Measured on the default cloth (2 m, 21 x 21 particles, 0.5 kg) after 10 seconds: held by two corners, the threads at the corners are 7.6% longer with 10 substeps and 2.5% with 20 (17.6% and 6.8% at the bottom of the first swing); held by its whole edge, 1.3% and 0.3%. More substeps, fewer and heavier particles, or more pins: not a stiffer constraint, which is already rigid.
- The distance constraints are solved by color: two constraints of the same color never move the same particle, so the ones of a color may be solved in any order, or all at once (what a GPU, or many threads, need). A constraint takes its color when it is added, the first that is free at both its particles (a `uint64_t` of taken colors for each particle), and gives it back when it is removed: nothing is ever recolored, and the indices of the constraints stay the ones their objects keep. A fixed particle is moved by nobody, so it takes no color (a thousand ropes that hang from one point are one color), and a constraint between two fixed particles has none (`NoColor`) and is not solved. A rope has 2 colors, a cloth 13 (12 constraints move a particle in its middle). The colors are 63: beyond them (a particle that more than 63 constraints move) a constraint is `SerialColor`, and those are solved one after the other, never at once. The solve reads a copy of the constraints sorted by color, made again at the next step after any is added or removed. Color after color is still one after the other, as XPBD wants: the result is not the one of the order they were added in, but as good.
- The physics runs before `TransformSystem`, so the `WorldTransform` it would read is a frame old: it finds where entities are with `TransformUtils::ComputeWorldTransform()`, which walks up the relative transforms.
- A fixed particle that follows an object moves a part in each substep (`MoveFixedParticle`), so what it holds gets its motion; put there at once, it is jerked and stopped. Pulling a rope by 5 m in a step is 300 m/s: it flies, as a real one would.
- Positions are floats relative to the origin of the solver (`PhysicsSettings::Origin`): precise within about 100 m of it (measured, 10 cm/s for 10 s: 0.7% off at 100 m, 10% at 1 km, stuck at 10 km, because the substeps make the increments tiny). Doubles were not chosen: the GPU is slow with them, and the renderer is in floats anyway.
- What is drawn is between the last two steps, with `FrameTime::FixedStepAlpha`.
- The physics does not draw, and who draws does not know the solver. At every update `PhysicsSystem` writes from scratch the resource `ClothShapes`: where the particles of each cloth are drawn, in the world. `ClothMeshSystem` reads it: it makes each cloth a mesh node once (`MeshShapes::MakeGrid`, a vertex for each particle in the same order, a two-sided material), and at every frame moves the vertices there, in the space of the entity, with the normals of the surface (from the neighbors of each vertex) and the `BoundingBox` of the entity. It runs after the physics and before `TransformSystem`, so a mesh made now is placed with its node in the same frame. A cloth on an entity that already has meshes is not drawn; one whose description changed keeps the mesh it had, as it keeps its particles.
- Decided on 2026-12-03: when the physics is on the GPU the vertices of a cloth are written there, without coming back. So `ClothShapes` has two lists. The cloths simulated on the CPU, with the positions of their particles in the world: `ClothMeshSystem` moves their vertices on the CPU and sends them (`MeshStore::Update`). The cloths simulated on the GPU, with only where their particles are in the two buffers of the solver (the names of the buffers, the alpha between them, the origin): `ClothMeshSystem` gives them to `ClothVertexWriter` (a plain class in `RenderingComponents/`, with the compute shader `ClothVertices.glsl`), which writes positions and normals of all the cloths in one dispatch straight into the buffers of `MeshStore` (`GetPositionBuffer`, `GetNormalBuffer`: three floats for each vertex, so the shader sees arrays of floats, not of vec3). Who draws still does not know the solver: it knows a resource with the names of two buffers. The particles of the GPU are read back only for the debug lines, which are drawn from the CPU.
- The box of a cloth whose vertices are written on the GPU is the only thing that comes back, and nothing waits for it. The same dispatch finds it (`atomicMin`/`atomicMax` on the floats turned into integers that sort the same way), a fence says when the GPU has made it, and `ClothVertexWriter::TakeBounds` gives it in a later frame, usually the next, with the entity it belongs to. While some boxes are awaited the writes in between ask for none, and write theirs in a buffer that nobody reads: reading a buffer waits for everything that writes it, also what was asked later. The box is late, so the mesh (`MeshStore::SetBounds`, which `GpuScene` culls by) and the entity (`BoundingBox`) get it enlarged by how much it changed since the one read before (`ClothMesh::ReadBounds`), as if the cloth went on that way. A test draws a cloth that falls into the view from above it: with the box left where the mesh was made it is culled and never seen.
- A solver with nothing to simulate still makes its step for the planes: a floor that moved before the first cloth came is where it was moved to, and not on its way from where it was made, which would throw the cloth at the speed of that whole way in one step.
- Contacts: each particle that collides is a sphere (`ParticleCollision::Radius`). The pairs that may touch are found once for each step, with a `SpatialHash` (a uniform grid hashed into a table, rebuilt with a counting sort); the substeps only check those pairs. The particles of one object do not collide with each other (the segments of a rope overlap), unless it says so (`WithEachOther`, loose particles).
- Which pairs: the ones that touch during the step if each particle goes straight at the velocity it has (the closest approach of the two, an exact test). To find them without checking every pair, each particle is put in the hash as points along its path, seen by who moves as most of the particles that collide with everything do (the middle value of each coordinate of their motions; of all, when there are none): a pile at rest and a block that falls together are then single points, however fast, and only what does something else costs more. Never go back to one margin for everybody from the fastest particle: 216 particles in free fall went from 0 to all the 23220 pairs in 5 seconds (1.4 to 18 ms a step in Debug), because the margin grew with the speed. A fast particle that a plane or a still particle may stop is "stoppable": it is also checked, anywhere on its path, against what comes behind it, which becomes stoppable in turn (a column that lands fast went through itself by 5.4 m without this).
- Contacts on the GPU (`GpuParticleSolver`, when any two particles can touch; otherwise the substeps end with `ParticleVelocities.glsl` alone, as before). Not the algorithm of the CPU moved there, because that one solves a contact after the other, each from what the ones before it left (Gauss-Seidel), and many invocations cannot wait for each other: on the GPU every particle is pushed at once, from where the others were before any was (Jacobi). What follows from that, each measured:
  - The contacts are looked for in every substep, where the particles are (`ParticleGrid.glsl`, `ParticleCells.glsl`): a grid hashed into a table as `SpatialHash`, with cells as large as two of the largest particle, but kept as lists instead of sorted: the table has the first particle of each slot and each particle the next, written by all at once with `atomicExchange`. A candidate is taken only from the cell it is in, so that the particles of the cells that share a slot are found once. There is no path along the step as on the CPU: two particles that go through each other in a substep miss each other (120 m/s for spheres of 10 cm with 10 substeps, 24 m/s for a cloth 2 cm thick).
  - Two shaders, each looking at the neighbors once: `ParticleContacts.glsl` pushes each particle out of the ones it overlaps and then out of the planes, and writes where it is in another buffer (the others are still reading where it was), which is swapped with the one of the positions: so `GetPositionBuffer()` changes at any step. `ParticleContactVelocities.glsl` then sets the speeds along the normals, of the particles and then of the planes, which it finds again from where the particle was pushed to, with what had changed its motion until then (the first shader leaves both to the second: `MovedParticle`), because the friction of a plane moves the particle, and the plane after it must be found where the first shader found it.
  - A particle that several contacts push the same way would go that many times too far, since each pushes as if it was alone. So a contact pushes by 1 / how crowded the contacts of its two particles are (`FindCrowding` in `ParticlePairs.glsl`: the most that the contacts of a particle push along the normal of one of them; 1 for two on opposite sides, 2 for a sphere on three others), the larger of the two, taken from the substep before, which both know: the same number on both sides, so the momentum does not change (measured: 1e-4 of 70 kg m/s, 300 spheres of four masses falling into each other). Half as much again when a particle has several contacts: without it a column never stops, its contacts handing the same error back and forth.
  - Leaving an overlap that was already there counts as a motion for the sum of the pushes on a particle, up to a limit, not for each push as on the CPU (`LeavingLimit`). What holds up a sphere of a pile is the little by which the push from below is more than the one from above, and each of the two is large, because pushed all at once the spheres lie a little into each other, the more the taller the pile: with the limit on each push a column of 20 spheres sank to 2.16 m of 3.9. Now it stands at 3.885 (3.894 on the CPU), and a column of 50, which on the CPU sinks to 7.5 m of 9.9, stands too, going up and down by a few centimeters for some seconds.
  - How crowded: a contact counts for how deep it is, of the deepest one of the particle. Counted each as one, the many contacts that barely touch (as the ones between the particles of a cloth that is kept out of itself) made the one that mattered push less: a cloth that hangs by two corners and folds on the floor stayed at 0.44 of the distance its particles are kept at, and at 0.63 or 0.80 with the depths, as its folds happen to fall (1.00 on the CPU).
  - What is worse than on the CPU: a pile is softer (see above), a cloth that folds on the floor gets to 0.65 of the distance it is kept out of itself at while it falls instead of 0.89 (it lies at 1.00 on both), a column of 8 that lands at 20 m/s goes 14.7 cm into itself for a moment instead of 10.4, a column hit at 36 m/s comes back up at 2.3 m/s instead of 1.4. What a pile does is not the same from a run to the next in its last digits: the order of the lists is the order in which the GPU happened to run, and the sums of the pushes are made in that order. Test what a pile does (at rest, not in the floor, not in itself), never where each sphere is.
  - Only the particles that have something to touch are in the grid and look around, as on the CPU: once in a step `ParticleRegions.glsl` marks the regions (1 m, hashed as the cells) where each particle that collides may be during the step with its group, and the particles of an object whose regions were marked by its group alone are left out. Without it 1000 cloths that lie apart took 12.5 ms instead of 5.2.
- Friction (`ParticleSolverSettings::Friction`, from `PhysicsSettings`, 0.5 unless told otherwise; one for the whole scene, as the restitution): a contact that pushes also takes back what its two sides slid along each other in the substep, all of it or as much as the friction times how far it pushes (Coulomb), shared between two particles as the push is. In the positions and in what counts as motion, in the same place where the contact pushes, on both solvers (`SlideTakenBack`): not in the velocities afterwards, which is simpler but lets what lies on a slope go down by what the gravity moves it in a substep, every substep (1.6 cm/s). What lies on a slope stays when the friction is more than the tangent of the slope, and what slides on a floor stops after v * v / (2 friction g): both tested. Spheres let go in a block make a heap with it (1.01 m high of 1.25 on the CPU, 0.65 on the GPU, where a pile is softer) and a single layer without. A plane does not carry what lies on it sideways, a sphere or a box does: see the solids below.
- A shader file can include files (`#include "Name.glsl"`, resolved by `Shader` next to the file, with `#line` so that the errors keep the lines of their files): what two shaders must do the same way is written once (`ParticleColliders.glsl`, `ParticleCells.glsl`, `ParticlePairs.glsl`). A compute shader uses at most 8 storage buffers, at bindings 0 to 7, which is what OpenGL 4.6 guarantees: the shaders of the contacts bind theirs where the ones of the constraints are in the others.
- Only the particles that have something to touch are searched (`GetSearchedParticleCount`). The particles of an object that does not collide with itself (a cloth, a rope) are searched only where the box of another object, swept along the step, meets theirs; they are kept in a second hash, so that they never find each other: they look among the particles that collide with everything, and among the other objects only when one is near. Without this a cloth of 441 particles moved by 0.5 m in a frame took 30-1170 ms a step instead of 8 (Debug), with no pair to find: every particle looked around all along its path, among the paths of its neighbors. Now 5 ms at any speed, and 18-25 ms in the worst frame when it is swept through a pile of 216 spheres (it was 350-3300).
- When you change the search, measure the three scenes it was tuned on: a pile at rest, a block in free fall, a cloth moved fast alone and through a pile. Each of them was once 10 to 100 times slower with a search that the other two liked.
- Known limits: a particle that an impact throws off its path may miss, for the rest of that step, what it was not going to meet (it is taken out of it afterwards). The contacts are checked at the end of each substep: a thin particle that crosses a sphere within one substep (2 cm thick at 120 m/s, through a sphere of 10 cm) may go through it.
- A contact pushes the two out of their overlap, but only the part of the push that stops what they came closer by in this substep becomes velocity, plus what the gravity gives in `LeavingSubsteps` (16) substeps. The rest only moves them: it takes them out of an overlap that was already there (a hard impact, a plane put on them), which is not a motion. With all of it as velocity, a pile thrown at 30 m/s threw itself again at 33 m/s at every landing, forever. The allowance is what holds a pile up, so it is tuned by measuring: with 0 a column of 20 spheres sinks 43 cm into itself, with 16 it sinks 6 mm, with 60 a column hit hard comes back up at 1.8 m/s, with 250 at 14.
- Two spheres in exactly the same place are pushed apart upwards: a plane put over a pile leaves the spheres of each column at the same point.
- After the velocities of a substep, the contacts that pushed set the velocity along their normal: the impact speed times the restitution, or what it already was if they were going apart. Without it, two particles that start 4 cm into each other fly apart at 24 m/s (the push divided by the substep). Impacts slower than what the gravity adds in two substeps do not bounce, or a particle at rest would jitter.
- Colliders are components that do not know the solver (`PlaneCollider`, `SphereCollider`, `BoxCollider`, `CapsuleCollider`): the system turns them into planes and solids of the solver at every frame, where their entities are. A new kind of solid is a value of `SolidKind`, which is the number the shaders know it by, its distance in `FindSurface` of `Solid.cpp` and of `ParticleColliders.glsl` (the two must give the same), its reach in `FindReach`, a component, a function of `PhysicsFactory`, a view in `PhysicsSystem::_placeSolids` and its lines in `_drawDebugLines`: nothing else knows the kinds. A sphere, a box and a capsule are as large as the scale of their entity makes them, unlike the objects made of particles, whose sizes are in meters: a collider is the shape of what is seen there. An entity may have one of each kind.
- The solids (`Solid`, `MovingSolids`, next to `MovingPlanes`): a sphere or a box that nothing moves but who put it there. `FindSurface` says how far from its surface a point is and which way is out: from the nearest point of a box when the point is outside (a face, an edge or a corner), through its nearest face when it is inside. A particle is pushed out as from a plane, by the same code (`pushOut` in `ParticleSolver::_solveContacts`, `PushOut` in `ParticleColliders.glsl`): what a plane and a solid give it is a way out, how far in the particle is, and how the surface moves there. A solid that is moved goes there during the next step, a part in each substep, turning the shorter way round, and its surface has a velocity everywhere (the one of its center, plus what its turning adds at that point): along the normal it throws what it meets, as a plane does, and along the surface it carries what lies on it, as much as the friction holds (a box that goes sideways at 1 m/s has what lies on it 10 cm behind, with a friction of 0.5). A plane does not carry: of how a plane moves the solvers know only how fast its surface goes along its normal. The solids are looked for where the particles are in each substep, on both solvers: a particle that goes further than a solid is thick in a substep goes through it, which a plane, that has no other side, never lets happen. On the GPU the planes and the solids are in one buffer, one after the other, because the first shader of the contacts already uses the 8 that a shader may.
- A plane that moves throws what is on it: `ParticleSolver::MovePlane` takes it to its new place during the next step, a part in each substep, and its contacts use the speed of its surface where the particle is (a plane that turns lifts faster far from the hinge). `SetPlanes` puts planes at once, and takes out what is under them without throwing it: `PhysicsSystem` uses it only when the set of colliders changes (each plane is matched to its entity, not to its index), and `Translate` moves the planes with the particles when the origin changes. As for the anchors, the whole motion of a frame happens in its first step. A plane that moves faster than a sphere is thick in a substep (120 m/s for 10 cm) launches too fast and scrambles the pile: measured 124 m/s for a floor at 90.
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
- A mesh that changes shape keeps its place in the shared buffers: `MeshStore::Update` sends its new positions and normals (the triangles and the texture coordinates stay) and computes its bounds again. `GpuScene` keeps a copy of the bounds for the culling: it compares `MeshStore::GetBoundsVersion()` at every update and, when it changed, sends the bounds again without making the commands again. A test moves a mesh away from its entity and checks that the culling follows it.
- A surface that is seen from both sides (a cloth, a leaf, a sheet) has `MaterialAsset::IsTwoSided`, as in the commercial engines and in glTF (`doubleSided`): the back faces are not culled, and the fragment shader turns the normal of a back face (`gl_FrontFacing`), so that each side is lit from its own side. `GpuScene` puts the batches of the two-sided materials last, so that the culling of faces changes once in a pass; the shadow pass and the picking draw them from both sides too. `ModelLoader` reads it from the models (`AI_MATKEY_TWOSIDED`, which is `doubleSided` in glTF). Not there yet: the inspector does not show it, because the panels of the editor do not reach the stores of the assets, and a material is shared by all that use it.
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
