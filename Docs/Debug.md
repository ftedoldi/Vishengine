# Debug code

The code that exists only to look inside the engine (debug lines, the culling view, its counts) is in `Debug/`, apart from the
code of the game. The game does not know it; the debug code reads what the game publishes. `ArchitectureTests` checks it
(`TheGameDoesNotKnowTheDebugCode`: no file of the game includes `Debug/`, but `Core/App`, which puts the debug part in the
pipeline).

## Why

Mixed with the game, the debug code made it hard to read: a flag for the lines next to the gravity, a field of the culling view
in every render target, a hundred lines of drawing in the physics. Apart, each file is either the game or a way to look at it.

## The debug code reads, the game publishes

In an ECS the data is public, so a debug system can read what it shows and draw it itself, as the culling view reads the GPU
scene. A system of the game then has no debug line in it, not even behind a flag. What a system keeps inside, and the debug
code needs, it publishes as data:

| What is shown | Published by | As | Drawn by |
|---|---|---|---|
| Particles and constraints of the simulation | `PhysicsSystem` | `PhysicsState`: spans into its arrays | `PhysicsDebugSystem`, in `DebugLines` |
| Particles and constraints of the effects | `PhysicsEffectsSystem` | `PhysicsEffectsState`: pointers to its buffers | `PhysicsDebugSystem`, as `ParticleLines` for `DebugPassSystem` |
| Solids | `PhysicsSystem` | `PhysicsColliders`: the ones that the particles collide with, meshes included | `PhysicsDebugSystem` |
| Planes | nobody: they are already components | `PlaneCollider` and the transform | `PhysicsDebugSystem` |
| The ray of a click in the viewport | `PickRequestSystem` | `ViewportClick`, for the frame of the click | `PickingRaySystem` of the editor |
| What a frustum keeps | `GpuScene` | `Cull`, `ReadCullingCounts()` | `DebugPassSystem` |

The spans of `PhysicsState` and `PhysicsColliders` cost nothing, but are valid only until the next update of the physics, which empties
them when it is destroyed. The effects also say which buffer of the GPU has all its constraints in order, for the lines: the solver sends them
there again when they change, also with the lines off, beside the colored ones it steps with.

`PhysicsState`, `PhysicsEffectsState`, `PhysicsColliders` and `ViewportClick` are not debug code: they say what the physics simulates and
where a click picks, for whoever wants to know, as `ClothShapes` says where the cloths are.

## The folders

| Folder | What | Who may include it |
|---|---|---|
| `Debug/Draw/` | The lines and what makes them: `DebugLines`, `ParticleLines`, `DebugShowFlags`, `VE::PhysicsDraw` | `Core/App`, `Editor`, `Debug`, the tests |
| `Debug/Components/` | `DebugView`: what the debug layers of a render target show | the same |
| `Debug/Rendering/` | What draws the debug layers: line drawers, `CullingOverlay`, `VE::DebugPasses` | the same |
| `Debug/Systems/` | `PhysicsDebugSystem`, `DebugPassSystem` | the same |
| `Debug/DebugPipeline` | The only place that knows the debug systems of the engine and their order; run by `RenderPipeline` after the passes of the game | the same |
| `Editor/Systems/Debug/` | `PickingRaySystem`, run by `EditorApplication` after `PickRequestSystem`: the click is gone by the time of the render | the editor |
| `Editor/Panels/Debug/` | The culling view and the profiler | the editor |

A render target says which layers it draws, debug ones included (`RenderLayer`): that is its show flags. One list, because the
culling on the GPU numbers them with bits that `HiddenInLayers` uses, and a mesh may be hidden in a debug layer as in any other.
What the debug layers need besides, such as the camera whose culling is shown, is in a `DebugView` on the target: a target
without one has no debug settings. `DebugShowFlags` says which debug lines are made in the whole scene (the physics, the picking
ray): the Show part of the Debug menu of the editor.

## What changed when it was split

- `RenderTarget` had `CullingViewpoint` and `ShownCullingViewpoint`. The second is `DebugView::ShownCullingViewpoint`. The first,
  which made a target draw only what another camera kept, was used only by the tests after the culling view moved to the colors,
  and was removed: a debug field read by every pass of the game.
- `PhysicsSystem` drew its debug lines itself, about a hundred lines, behind `PhysicsSettings::DrawDebugLines`, next to the
  gravity. First they became functions of `VE::PhysicsDraw` that it called when `DebugShowFlags::PhysicsLines` was on; then it
  stopped calling them, and publishes `PhysicsState` for `PhysicsDebugSystem`.
- `PickRequestSystem` added the ray of a click to `DebugLines`; it says it in `ViewportClick`.
- `DebugDrawSettings` of the editor became `DebugShowFlags`.
- `CullingCounts` is in `RenderingComponents/`, as the result of `GpuScene::ReadCullingCounts()`, a query of the GPU scene like
  `ReadVisibleEntities()`; the debug pass keeps the last one as a resource.

The profiler (`Platform/Profiler`, `PROFILE_SCOPE`) stays where it is: it is in many places of the game.
The picking is a tool of the editor, not debug code.

## Next

An option of CMake that leaves `Debug/` out of the build. Since the game does not include it, only `Core/App` and the editor would
change. Not worth it until a game ships: with its flags off, the debug code costs a few tests in a frame.
