# Debug code

The code that exists only to look inside the engine (debug lines, the culling view, its counts) is in `Debug/`, apart from the
code of the game. The game does not know it, but for the debug drawing; the debug code reads the game. `ArchitectureTests`
checks it (`TheGameDoesNotKnowTheDebugCode`).

## Why

Mixed with the game, the debug code made it hard to read: a flag for the lines next to the gravity, a field of the culling view
in every render target, a hundred lines of drawing in the physics. Apart, each file is either the game or a way to look at it.

## The folders

| Folder | What | Who may include it |
|---|---|---|
| `Debug/Draw/` | What the game may use: `DebugLines`, `ParticleLines`, `DebugShowFlags`, `VE::PhysicsDraw` | everybody |
| `Debug/Components/` | `DebugView`: what the debug layers of a render target show | `Core/App`, `Editor`, `Debug`, the tests |
| `Debug/Rendering/` | What draws the debug layers: line drawers, `CullingOverlay`, `VE::DebugPasses` | the same |
| `Debug/Systems/` | `DebugPassSystem` | the same |
| `Debug/DebugPipeline` | The only place that knows the debug systems and their order; run by `RenderPipeline` after the passes of the game | the same |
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
- `PhysicsSystem` drew its debug lines itself, about a hundred lines. They are functions of `VE::PhysicsDraw`, which it calls
  when `DebugShowFlags::PhysicsLines` is on: the physics knows what its particles are, the drawing knows how to show them. The
  flag was `PhysicsSettings::DrawDebugLines`, next to the gravity.
- `DebugDrawSettings` of the editor became `DebugShowFlags`.
- `CullingCounts` is in `RenderingComponents/`, as the result of `GpuScene::ReadCullingCounts()`, a query of the GPU scene like
  `ReadVisibleEntities()`; the debug pass keeps the last one as a resource.

The profiler (`Platform/Profiler`, `PROFILE_SCOPE`) stays where it is: it is in many places of the game.
The picking is a tool of the editor, not debug code.

## Next

An option of CMake that leaves `Debug/` out of the build: `Debug/Draw/` would then do nothing, and
`DebugPipeline` would not be run. Not done yet.
