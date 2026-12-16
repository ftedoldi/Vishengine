# Debug code

The code that exists only to look inside the engine (debug lines, the culling view, its counts) is in `Debug/`, apart from the
code of the game. The game does not know it, but for the debug drawing; the debug code reads the game. `ArchitectureTests`
checks it (`TheGameDoesNotKnowTheDebugCode`).

## What Unreal does

Read in the documentation of Unreal Engine 5:

- the code is in modules, and "the most common module types are `Runtime` and `Editor`, which are used for in-game classes and
  editor-only classes, respectively"
  ([modules](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-modules));
- the Shipping configuration "strips out console commands, stats, and profiling tools", and Test is Shipping with some of them
  back ([build configurations](https://dev.epicgames.com/documentation/en-us/unreal-engine/build-configurations-reference-for-unreal-engine));
- what a viewport shows is chosen in its Show menu: show flags such as Collision, Bounds and Camera Frustums, and a Developer
  section with Log Visualizer and Gameplay Debug
  ([show flags](https://dev.epicgames.com/documentation/en-us/unreal-engine/viewport-show-flags-in-unreal-engine)).

From memory, not read: `DrawDebugLine` and the others of `DrawDebugHelpers.h` can be called from any game code, and are compiled
to nothing in Shipping.

## The folders

| Folder | What | Who may include it |
|---|---|---|
| `Debug/Draw/` | What the game may use, as `DrawDebugHelpers`: `DebugLines`, `ParticleLines`, `DebugShowFlags`, `VE::PhysicsDraw` | everybody |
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

The profiler (`Platform/Profiler`, `PROFILE_SCOPE`) stays where it is: it is in many places of the game, as the stats of Unreal.
The picking is a tool of the editor, not debug code.

## Next

An option of CMake that leaves `Debug/` out of the build, as Shipping does: `Debug/Draw/` would then do nothing, and
`DebugPipeline` would not be run. Not done yet.
