---
name: entt-ecs-performance
description: Use it when writing or optimizing EnTT loops and data in Vishengine. It covers views and groups, iteration, component layout, bulk operations, sorting, signals, multithreading and measuring.
---

# Performance with EnTT

The architectural rules of `entt-ecs-architecture` come first: an optimization that adds dependencies between systems, or structural changes in the middle of an iteration, is not acceptable. Do not optimize without measuring. Version in the project: EnTT 4.0 (`Libs/entt`).

## Measured in this project

Release, GCC, 50,000 moving entities unless noted. Measure again before deciding otherwise.

| Test | Result |
|---|---|
| Owning group `<RelativeTransform, WorldTransform, Relationship>` in `TransformSystem` | no gain, up to +15% in scattered order: views stay |
| Reactive storage on every movement | 0.26 ms against 0.02 ms of a list |
| Scattered access instead of the order of the storage | about +65% |
| `patch()` of the meshes, on a single thread | about 25% of `TransformSystem` with 8 threads |
| Validating with `storage.contains()` in the hot loop | +0.01-0.04 ms |
| From EnTT (snapshot before 3.14) to 4.0 | no difference |
| Writing 100,000 poses: `SetRelativeTransform` one by one, `SetRelativeTransforms` (storages found once), only the pose without the flag | 1.50, 0.93, 0.59 ms. Inserting the flags with `storage.insert()` is not faster than one by one |
| Telling `GpuScene` what moved with a list in `TransformChanges`, instead of `patch()` on each mesh entity | 0.06-0.1 ms less at 100,000: the meshes are already collected in parallel, the work only moves into `GpuScene`. Not done |
| A single entity for the objects with one mesh, without the mesh entity | no difference in the frame at 100,000. Not done: it would add a second shape of object to every system and panel |
| `VishengineBenchmarks`, 100,000 cubes that all move, per object and frame | about 50 ns, linear from 10,000 to 100,000: writing the pose 15 (mostly inserting `TransformDirtyFlag`), `TransformSystem` 12, octree 13 (22 when they change cell), `GpuScene` 5. The octree, and the world boxes it needs, are now only kept up to date by the editor |
| Contacts of 1000 loose spheres (`ParticleSolver`, 10 substeps), one step | at rest in a pile 0.60 ms, of which about 0.4 finding the pairs; in free fall at 82 m/s 0.34 ms, the same at any speed. Finding the pairs is nearly all `SpatialHash::ForEachNear` (27 cells for each particle): the test of each candidate must reject the far ones before any division or square root (0.55 to 0.43 ms), and the empty slots must be skipped before they are remembered (free fall: 0.47 to 0.34 ms). In Debug the same steps are about 12 and 6 ms |
| A cloth of 441 particles (2400 constraints, 10 substeps), one step | 0.18 ms (0.28 before the constraints were solved by color), the same when it is moved by 2 m in a frame: alone or over a floor none of its particles is searched for contacts. Swept through a pile of 216 spheres: 1.3-2.3 ms in the worst frame (measured before the colors). In Debug 5 ms, and 18-25 in that frame |
| Each color of the distance constraints on several threads (`ThreadPool::ParallelFor`, an experiment of 2026-12-03, not in the code), one step | 240,000 constraints: 18.5 ms with 1 thread, 12.4 with 2, 6.7 with 4, 4.0 with 8, in chunks of 256 constraints (64: 4.8; 1024: 4.9; 4096: 7.6). One cloth of 441 particles (about 190 constraints for each color): 0.18 to 0.17 ms, nothing. The constraints are 93% of the step of a cloth (17.2 of 18.5 ms; integrating 0.8, velocities 0.4). Not done: the solver may not include `Core/`, and a fixed particle, which takes no color, must then not be written by the constraints that hold onto it |
| An update of `PhysicsSystem` with default cloths (441 particles each, 10 substeps, one step, drawn through `ClothShapes`; the time includes waiting for the GPU to finish; RX 9070 XT), all on the CPU against ropes and cloths on `GpuParticleSolver` | 1 cloth: 0.19 ms against 0.35; 4: 0.79 against 0.36; 16: 3.1 against 0.39; 100: 19.4 against 0.65; 1000 (441,000 particles): 207 against 5.3. The GPU costs about 0.35 ms whatever it simulates (its dispatches), so a single small cloth is slower there, and 4 are already twice as fast (2 or 3: not measured). Reading the particles back and writing `ClothShapes`: 0.2 ms of the 0.65 for 100 cloths, 1.9 of the 5.3 for 1000 (without anybody who draws them: 0.44 and 3.4). The first measure after the shaders are made is slower (0.53 for 1 cloth): warm up before measuring. With the cloths on the GPU what costs the most is no longer the physics but `ClothMeshSystem`, which still moves the vertices on the CPU (to the space of the entity, normals, `MeshStore::Update`, bounds): 100 cloths 1.6 ms against 0.83 of the physics, 1000 cloths 14 ms against 7 (measured with a `glFinish` after each of the two, which makes both a little slower than above) |
| The vertices of the cloths written on the GPU by `ClothVertexWriter` (a dispatch for all the cloths, the boxes read a frame late without waiting), instead of read back and moved on the CPU; same scenes and same way of measuring as the row above | 100 cloths: physics 0.61 ms, meshes 0.15 (1.6 before). 1000 cloths (441,000 particles): physics 3.4 ms (7 before, with the particles read back), meshes 0.30 (14 before). The CPU works 0.04 ms a frame for 100 cloths and 0.16 for 1000, the rest is the GPU: against 21 ms for 100 cloths all on the CPU (19.7 the physics, 1.3 the meshes) |
| The contacts between particles on `GpuParticleSolver` (the grid made again in each of 10 substeps, every particle pushed at once; one step, with a `glFinish`; RX 9070 XT) | Spheres in a pile, against `ParticleSolver`: 1000: 2.2 ms against 1.4; 10,000: 2.6 against 16; 64,000: 8.0 against 131. Measured again on 2026-12-04 on a block of spheres let go a little apart, which falls into a heap, at its slowest: 64,000: 3.3 ms (51 ns a sphere), 512,000: 42 ms (81 ns), 1,000,000: 156 ms (156 ns): each costs up to three times as much when they are many. (An earlier measure, 243 ms for 512,000 and 632 for a million, was on a pile that was not written down and could not be made again: write the scene of a benchmark down.) Of a step of 512,000: making the grid 5%, the contacts 60%, their velocities 30%, the last two because each looks into 27 cells for every particle; so making the grid once in a step instead of once in a substep would save a twentieth. Mixing the bits of the hash better changed nothing, nor did cells twice as large; finding the slot of a cell by wrapping instead of hashing (near cells near in memory, as Warp does) is slower when the heap is larger than what wraps (49 ms for 42). Done since: the shader of the contacts lists the particles each one touched (16 at the most, `ParticleMoved.glsl`) and the one of the velocities goes through that list instead of looking into the 27 cells again: 64,000: 2.6 ms, 512,000: 33 ms, a fifth less (400 cloths that fold on the floor: 4.5 ms, as before); going through a list costs about a third of looking into the cells. Written and read field by field: the whole struct, twice as large as before, made the cloths 17% slower. A million takes as long as before (185 ms): in a heap of 100 layers the spheres at the bottom are pressed into more than 16 others, and are looked for again. Not done, and only to be done if the user asks or a request of theirs needs it: the same list made once in a step for the contacts too, from a grid sorted by cell (Green, Hoetzlein, Flex, Mueller). It is where the remaining 60% is (512,000 would go from 33 ms to about 18 to 20, an estimate), but the list then holds what may touch during the step: it needs a margin, which the cloths have (their speed is limited) and the loose spheres do not, and it rewrites the shaders of the contacts. The least it costs is 0.3 ms (2 spheres), and 1000 spheres that touch nothing cost 0.9: a dispatch lasts as long as its slowest invocation, which looks into 27 cells one after the other. Cloths that lie apart (441 particles each, 2 cm thick, so they collide): 100: 0.70 ms against 0.46 when they do not collide at all; 1000: 5.2 against 3.4. It was 12.5 for 1000 when every particle looked around: `ParticleRegions.glsl` leaves out of the grid the ones with nothing near. 1000 cloths and one sphere of half a meter far from them: 7.0 ms; it was 13 when a particle marked the regions as far as the largest radius beyond its own, which made nearly every cloth look around |
| Cloths that are kept out of themselves (`Cloth::CollidesWithItself`, `ParticleCollision::SelfDistance`; 441 particles each, lying apart; one step, with a `glFinish` on the GPU; RX 9070 XT), against the same cloths that go through themselves | On the GPU: 1 cloth 0.86 ms against 0.37; 100: 1.0 against 0.71; 1000: 14 against 5.6. On the CPU: 1 cloth 0.46 ms against 0.19; 100: 45 against 20. All their particles are in the grid and look around in every substep, with nothing to find while the cloth is flat. It was twice as much (1.25 ms for 1 cloth, 31 for 1000 on the GPU, 56 for 100 on the CPU) when the particles next to each other on a thread were kept apart too: each then touched its four neighbors at nearly every substep, which made the second shader of the contacts look around again |
| The same step in compute shaders (the experiment of 2026-12-03 that became `GpuParticleSolver`: a dispatch to integrate, one for each color, one for the velocities, in each of 10 substeps; no contacts; RX 9070 XT), one step | 240,000 constraints: 0.46 ms, against 19.5 on one thread (40 times) and 4.0 on 8; 1,500,000 constraints (a cloth of 251,001 particles): 1.8 ms against 135. One cloth of 441 particles: 0.32 ms against 0.18, because the 150 dispatches of a step cost about 0.3 ms whatever they do: the GPU wins from some thousands of particles, and 100 cloths cost as many dispatches as one. Reading the positions back in every step: 0.05 ms more for 56,000 particles, 0.4 for 251,000. After a second the particles are within 2 um of the ones of the CPU for a small cloth, 2-3 cm for one that fell by 5 m |
| Distance constraints solved color after color instead of in the order they were added (one thread, 10 substeps), one step | a third faster where a particle has many constraints: a cloth of 40,401 particles (240,000 constraints) 27.5 to 18.7 ms, 100 cloths of 441 the same (measured twice, a build after the other). 2000 ropes of 20 segments: 8.0 ms before, and 4.3, 5.9 or 7.3 after, the same within a build and different from a build to the next: not understood, do not compare ropes across builds. Not measured why it is faster; probably because in the order of a grid each constraint waits for the particle that the one before it has just written, while in a color no two share one and the processor works on several at once |

Views on a few entities (cameras, lights, targets) have nothing to gain: do not optimize them. A high `SwapBuffers` is usually VSync, not work. The same wait can show up in another scope: with VSync on, the driver may put it in the first call of the next frame that waits for the GPU. Measured on 2026-12-04 (Release, a cloth of 441 particles, debug lines on): `Physics`, which reads the particles back for the debug lines, showed 9-12 ms with VSync and 0.1 ms without it (1.3 ms in the frames that make a step); with a `glFinish` before it, the 10-13 ms were all in the `glFinish`. (The physics no longer reads them back: the lines of the particles on the GPU are drawn there, see `ParticleLines`. With the lines on, a frame of the physics with a cloth went from 0.61 ms to 0.01 in Debug when it makes no step, and from 2.0 to 0.09 when it makes one, the step itself, 0.8 ms of GPU, no longer being waited for.) So a scope that costs about a frame is suspect: turn VSync off (`DisplaySettings::VSync`, the checkbox of the profiler; the editor starts with it off) before believing it.

## Iteration

- Use `each()` (callback or range-for). Avoid `for (auto e : view) view.get<T>(e)` when you need all the components.
  ```cpp
  auto view = reg.view<Position, const Velocity>();
  view.each([dt](Position& p, const Velocity& v) { p.x += v.dx * dt; p.y += v.dy * dt; });
  for (auto [e, p, v] : view.each()) { /* ... */ }
  ```
- Ask for the entity in the lambda only if you use it.
- Never `reg.get<T>(e)` for a `T` that is already in the view: use the parameters of the lambda.
- Filter with `entt::exclude<...>` instead of `if (reg.all_of<Tag>(e)) continue;` in the body.
- Empty tags are not passed to the lambda: do not list them among its parameters.
- Views are cheap: create them in the system, in every frame. A view of several components picks the smallest storage as its pivot when it is created; if you know that a type is much rarer, force it with `view.use<T>()`.
- `entt::runtime_view` only for queries decided at run time (editor, scripting), not in hot loops.

## Views and groups

- **View**: the default. No maintenance cost, excellent for one component and for filters with a rare pivot.
- **Owning group** (`reg.group<A, B>()`, or partial `reg.group<A>(entt::get<const B>)`): the owned components are packed together, for a perfectly linear iteration. Only for the 2-3 hottest loops of several components, once measured.
  - A type can be owned by one group only (except for compatible nested groups).
  - Owned storages cannot be sorted on their own.
  - Adding and removing the types involved costs a bit more.
  - Declare all the groups at initialization, in one place: conflicts show up at once, and they are not created in the middle of a frame.
- **Non-owning group** (`reg.group<>(entt::get<A, B>)`): only if a view is measurably slower.

## Layout of the components

- Small and uniform components; separate hot data (read in every frame, e.g. transforms) from cold data (name, debug, settings).
- No `std::string`, `std::vector`, `std::map` or `std::function` in the components of hot loops; no `virtual`.
- Prefer trivially copyable types (`static_assert(std::is_trivially_copyable_v<Velocity>)` for the critical ones).
- **Tag or boolean field**: a tag is ideal for rare or stable states. A state that changes in every frame on thousands of entities is cheaper as a field, because every add/remove of a tag is a structural operation.
- References to other entities (hierarchies) cause random accesses: consider processing them by depth.

## Bulk operations

- Reserve: `reg.storage<T>().reserve(n);`
- Create: `std::vector<entt::entity> es(n); reg.create(es.begin(), es.end());`
- Assign: `reg.insert<T>(es.begin(), es.end(), T{...});`
- Destroy: `auto v = reg.view<Dead>(); reg.destroy(v.begin(), v.end());`
- Remove a component from everything: `reg.clear<T>();` (for event components on event entities use `destroy`, otherwise empty entities are left behind).

## Sorting

- Only when the access needs it (e.g. rendering by material or depth), not in every frame if the data does not change.
  ```cpp
  reg.sort<Renderable>([](const Renderable& a, const Renderable& b) { return a.z < b.z; });
  reg.sort<Transform, Renderable>();   // Transform follows the order of Renderable
  ```
- For almost sorted data use a suitable algorithm, e.g. `reg.sort<T>(cmp, entt::insertion_sort{});`.
- Storages owned by a group cannot be sorted.

## Signals and changes

- `patch`/`replace` raise `on_update`; changing through a reference does not. If nobody listens, changing directly in the loop is the cheapest.
- Do not connect listeners to hot components without need: every emplace/remove/patch calls them. For "what changed" on many entities use a list in a resource.
- Listeners must be light, and must not cause cascades of structural changes.

## Pointer stability

- By default storages swap and pop: removing moves the last element. Do not keep pointers to components.
- If stability is really needed, enable `static constexpr auto in_place_delete = true;` in the component. It costs tombstones and fragmentation; compact now and then (`reg.compact<T>()`) outside of hot loops.
- `static constexpr std::size_t page_size = ...;` only after measuring.

## Multithreading

- The registry is not thread-safe for structural operations (create/destroy/emplace/remove, creating storages or groups).
- Storages are created lazily: get the ones you need (`reg.storage<T>()`) before the parallel part. A `view` on a non-const registry may create a missing storage.
- In parallel: only read and write the components of the current entity; no structural changes; outputs go in buffers of each thread or chunk, joined at a sync point, in an order that does not depend on the threads.
- Random access iterators (single component views, groups) split well; the forward iterators of views of several components do not.
- Two tasks can run together only if what each writes does not overlap with what the other reads or writes. `entt::organizer` derives it from `const`/non-`const` parameters.

## Measuring

- Release build, with the EnTT assertions disabled (`NDEBUG` or `ENTT_DISABLE_ASSERT`).
- Profiler at the level of systems (`PROFILE_SCOPE` of `ScopedTimer.h`, a scope for each step of the pipeline).
- Also measure the real application on the large scene, not only microbenchmarks: idle, moving camera, everything moving. Turn VSync off (the checkbox of the profiler).
- `VishengineBenchmarks` (`Benchmarks/`) makes a large scene from code and runs the frame of `Game`: run it in Release before and after a change on the path of the moving objects.
- Check that a benchmark measures the engine and not itself: a `std::sin` of large arguments for each object cost more than writing its pose.
- Microbenchmarks with realistic data (number of entities, sparsity of the components), comparing view and group before introducing a group.
- Report the numbers before and after when you propose an optimization.
