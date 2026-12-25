---
name: entt-ecs-performance
description: What was measured and decided about speed in Vishengine. Load it when writing or optimizing loops over entities or particles, choosing the layout of data, using signals or threads on many entities, or measuring.
---

# Performance in Vishengine: what was decided

This is a record of decisions and of their reasons. It names nothing of our code on purpose. The numbers behind them are in the history of the architecture and physics documents of the docs folder, up to 2026-12-24.

The engine is for a huge number of simple things. The architecture comes first all the same: an optimization that makes systems depend on each other, or changes the structure of the registry in the middle of a loop, is not acceptable.

**Nothing is optimized, and no speed is claimed, without a measurement.** A number holds for the computer, the build and the version of the code it was taken with: most of ours are older than the move to Vulkan, and OpenGL was never timed against it. Measure again before deciding on one of them.

## Tried, and what came out

- **Groups of components instead of views**: no gain in the hottest loop, and worse in scattered order. Views stay. Do not introduce a group without a measurement of that loop.
- **Reactive storages for what changes on many entities in every frame**: about ten times slower than a list in a resource. They are for "what appeared since last time".
- **Going through entities out of the order of their storage**: about two thirds slower. Keep loops in the order of the storage.
- **Validating an entity in a hot loop**: costs next to nothing. Do it.
- **Writing many poses at once** is clearly cheaper than one by one: there is a bulk way, use it.
- **One entity instead of two for simple objects**: no difference in the frame. Not done, because it would add a second shape of object everywhere.
- **Keeping the spatial structure of the editor up to date in a game**: a large share of the cost of a moving object. So only the editor does it.
- **Many threads for the physics on the CPU**: by colors, inside one step, and not by groups of objects that do not touch each other: a pile is a single group. Loops that are too short stay in one thread, so a single small cloth gains nothing, and loses nothing.
- **The physics on the GPU** costs about the same whatever it simulates, until there is a lot. One small cloth is faster on the CPU, a few are not.
- **Particles that have nothing to touch must not search.** Every large win in the contacts came from leaving them out, not from a faster search.
- **Saving and loading a scene as text by name** is a matter of milliseconds for thousands of entities, and a real scene waits for its models: a binary format is not worth it for speed.
- **Leaving out what is hidden**: with it the camera of a dense city draws a hundredth of the objects, and the frame takes a third less, because the shadow maps are then most of it. What is saved is counted in the frame, not in objects.
- **On hold, by the user's decision**: a list of the neighbors of each particle made once in a step on the GPU, and splitting the masses in the contacts. Both are described in the notes: do not propose them unasked.

## Loops and data

- Iterate with the callback or the range of a view, take only what is used, and filter in the view, not in the body.
- Components of hot loops are small and trivially copyable, apart from cold data such as names and settings. No strings, no containers.
- A change through a reference tells nobody; replacing or patching tells the listeners. No listeners on hot components: for "what changed", a list.
- Removing a component moves another one into its place: no pointers to components are kept. Stable pointers cost holes: only if really needed.
- Create, assign and destroy in bulk when there are many.
- Sort only when an access needs it and the data changed.

## Threads

- The registry is not safe for structural changes: get the storages before the parallel part, and touch only the current entity in it.
- Outputs go in a buffer for each chunk, joined afterwards in an order that does not depend on the threads.
- Two tasks run together only if neither writes what the other reads. Writing back the same value is still writing.
- The result is the same to the last bit with any number of threads, and a test says so. Where the chunks begin never depends on the threads.
- The size of a chunk is measured, on a scene that is too small for it as well: what matters is how long a chunk takes against waking a thread.
- What is measured is the whole step, not the loop that was shared: the loops around it that stay in one thread get slower, because their data is now in the caches of the other cores. So the sizes are measured again when another loop is shared.

## Measuring

- Release build, assertions off, the first run thrown away (making the shaders is in it).
- Measure the application on a large scene too (idle, moving camera, everything moving), not only a small benchmark, and check that a benchmark measures the engine and not itself.
- **Turn off the wait for the display.** It hides in whichever call first waits for the GPU: a scope that costs about a frame is suspect.
- Write down the scene of a benchmark: one of ours could not be made again, and its number was worthless. And **look at what is measured**: a view that was the target of a whole work was a heap of pieces left at the origin of a model, with the camera inside. Measure in places where the camera of a game would be.
- Do not compare small differences across builds. Give the number before and after to who asked for the work. What stays in the project is the decision that it led to, here, and neither a comment nor a page of the docs folder.
