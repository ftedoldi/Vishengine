# Physics

The engine simulates ropes, cloths and loose particles that touch each other, themselves, and the solid things of the
scene. Everything is made of **particles**: points with a mass and a radius, held together by constraints. There are no
rigid bodies yet.

The method is **XPBD** (extended position based dynamics) with substeps, written in the engine. A constraint, as "these
two particles stay 10 cm apart", is satisfied by moving the particles, and their velocities follow from how far they
went. It is stable with any size of the step, and a stiff constraint costs no more than a soft one.

## In a scene

An object is an entity with one of these components; its particles are not entities. `PhysicsFactory` adds them, and the
editor from the **+** of the Hierarchy.

| Component | What it is |
|---|---|
| `Rope` | A line of particles that hangs from its entity |
| `Cloth` | A grid of particles, held by two corners, by an edge, or by nothing |
| `LooseParticles` | A block of particles that nothing links: marbles, sand |
| `PlaneCollider` | A plane that nothing goes through: a floor |
| `SphereCollider`, `BoxCollider`, `CapsuleCollider` | Solids, for what moves |
| `MeshCollider` | The triangles of a mesh, for the scenery |
| `PhysicsEffectTag` | Makes a rope, a cloth or loose particles an *effect*: see below |

The sizes of ropes, cloths and particles are in meters, whatever the scale of their entity. A collider is as large as
its entity: a box and a mesh are scaled along each axis, while a sphere and the ends of a capsule stay round, as
large as the longest side.

`PhysicsSettings` has the gravity, the friction, the restitution (how much things bounce) and the **substeps**. More
substeps make constraints stiffer and piles more solid, and a step costs as much more. That is what to change first when
something is too soft.

**The life of an object.** Its particles are made from the component, at rest where the entity is. When the component is
replaced they are made again; writing into it in place does nothing. The fixed particles of an object, as the end of a
rope, follow its entity.

## The simulation and the effects

There are two systems, which differ by what they promise:

| | The simulation: `PhysicsSystem` | The effects: `PhysicsEffectsSystem` |
|---|---|---|
| Objects | all, but the ones with a `PhysicsEffectTag` | the ones with a `PhysicsEffectTag` |
| Runs on | the CPU (`ParticleSolver`) | the GPU (`GpuParticleSolver`) |
| Can the game read where they are? | yes, at once | no: they are only drawn |
| Touch | the colliders and each other | the colliders and the other effects |
| For | what matters to the game | what is only seen, in large numbers: debris, sand, many cloths |
| Without a GPU, as on a server | works | is not there |

It goes in one direction: the simulation publishes its colliders (`PhysicsColliders`), and the effects read them. The
effects push nothing of the simulation, which does not know that they exist. What is new for a game goes in the
simulation only.

An effect costs about the same whether it is small or large, until it is very large: a single small cloth is faster in
the simulation, thousands of particles are faster as an effect.

What the two do in the same way is in `Core/Physics/`, which ties the solvers to the entities: which particles a
component asks for (`ParticleShapes`), the colliders of the scene (`SceneColliders`), how the objects follow their
entities (`ParticleObjects`), what has to be made again (`DescriptionChanges`, `StaleBodies`).

## A step

The simulation makes steps of the same length (`FrameTime::FixedSteps`). Each step finds once which particles may touch,
then is divided in substeps. A substep:

1. moves the particles freely, with their velocity and the gravity;
2. solves the constraints, each once: its particles are moved until it is satisfied, the lighter one more;
3. solves the contacts: particles that overlap are pushed apart, and the ones in a collider are pushed out of it, with
   friction;
4. gives each particle the velocity of the motion that it really made;
5. sets how fast the particles that touched leave each other, as the restitution says.

The constants that both solvers use are in `ParticleConstants.h`, and what the gravity does in a substep, which many
limits are measured with, in `GravityLimits`.

### Constraints

The only kind is the **distance constraint**: two particles, a length, and a *compliance*, how much it stretches for
each newton (0 is rigid). A rope is a row of them. A cloth has three groups: the sides of its squares, which do not
stretch; their diagonals, which keep a square from becoming a rhombus; and one between each particle and the second next
one, which resists folding.

Each constraint has a **color**, and two of the same color never move the same particle. So the ones of a color can be
solved all at once, by several threads or by the GPU, and the result does not depend on who does what. A constraint
takes the first color that is free at both its particles when it is added (`TakenColors`). There are 63; the ones beyond
get the *serial color*, and are solved one after the other.

A rigid constraint still stretches a little under a load, because it is solved once in each substep. The way out is more
substeps, or fewer and heavier particles.

### Contacts

Contacts are the most expensive part, so most of the code is there to look at as few pairs as possible. `ContactFinder`
runs once in a step:

1. it leaves out the particles that have nothing to touch, as the ones of a cloth with nothing near
   (`ContactCandidates`);
2. it finds which ones a floor or a still particle may stop on their way (`StoppableParticles`): those may touch what
   they would not meet going straight;
3. it puts the paths of the particles in a grid (`ParticlePaths`, `SpatialHash`). The paths are seen by who moves as
   most of the particles do, so a pile that falls all together costs as little as one at rest;
4. it keeps the pairs whose paths come close enough. In the substeps only those are checked.

`ContactSolver` then solves the pairs, by color as the constraints, and the colliders.

- **Friction** takes back what two sides slid along each other, up to the friction times the push. It works on the
  positions, so what is at rest on a slope stays there.
- **Overlaps that were already there**, as after a hard impact, are undone slowly, and do not count as speed beyond a
  small limit. Without the limit a pile that is hit would explode.
- **Slow impacts do not bounce**, or what lies on a floor would never be still.

### Objects kept out of themselves

A cloth that folds must not go through itself: nothing would untie it afterwards. With `CollidesWithItself` the
particles of an object are kept from each other as far as a thread is long, except the ones that are next to each other
at rest. A rope is kept so too, at the length of a segment.

Two particles that crossed cannot be told from two that did not, so they are kept from crossing:

- no particle goes further than a fifth of that distance in a substep (`SelfTravelShare`): such a cloth falls and moves
  at a limited speed, which more substeps raise;
- when the entity goes faster than that, the rest of its motion teleports the object as a whole;
- when a collider goes faster than that, the step gets more substeps, up to `PhysicsSettings::MaxSubsteps`;
- the fixed particles of an object that collides stay out of the colliders, even if its entity is in one.

It costs more: all the particles of such an object look around them.

### Colliders

A collider follows its entity. When the entity moves, the collider goes there during the step, a part in each substep,
so it pushes what it meets, and a solid carries what lies on it. It is never pushed back.

A `MeshCollider` has a tree of boxes over its triangles (`TriangleBvh`) and stops the particles from both sides, but
every particle near it looks for its nearest triangle in every substep. For what moves, a few spheres, boxes and
capsules cost much less.

## Several threads

`ParticleSolver` shares its loops among the threads of the engine (`VE::ThreadUtils::ForEachChunk`): the elements are
divided in chunks, and each thread takes the next one until there are none.

**The motion is the same to the last bit with any number of threads.** No chunk writes what another one reads, where the
chunks begin does not depend on the threads, and what each finds is joined in the order of the chunks.
`ParallelParticleSolverTests` checks it.

Waking a thread takes as long as moving some thousands of particles. So the chunks are large, a loop with a single chunk
stays in the thread that started it, and one small cloth gains nothing from more threads. The sizes of the chunks were
measured on the time of the whole step: measure them again when another loop is shared.

## The solver on the GPU

`GpuParticleSolver` makes the same substeps in compute shaders. Constraints are solved as on the CPU, with a dispatch
for each color. Contacts are not:

- **They are looked for in every substep**, where the particles are, in a grid that is made again each time
  (`ParticleGrid.glsl`, `ParticleCells.glsl`). Before that, once in a step, `ParticleRegions.glsl` divides space in
  large regions, and leaves out the particles that have nothing else in theirs.
- **All the particles are pushed at the same time**, each from where the others were. One with several neighbors would
  be pushed too far, so each contact pushes less when its particles are *crowded*: when several contacts push them the
  same way. The deepest contacts count more, and the two particles of a contact share the same number, or the momentum
  would change (`ParticlePairs.glsl`). A particle with more than one contact counts as half as crowded again: without
  it, a column of particles would never be still.
- **An overlap that was already there** counts as speed for the sum of the pushes on a particle, and not for each one:
  what holds up a sphere in a pile is the small difference between the push from below and the one from above
  (`ParticleContacts.glsl`).
- **The velocities of the contacts** are set by a second shader, `ParticleContactVelocities.glsl`, from the list of what
  each particle touched (`ParticleMoved.glsl`).

So a pile is a little softer than on the CPU, and what it does is not the same to the last bit from a run to the next.

The parts of the solver own a buffer or a few each: `GpuParticleBuffers`, `GpuConstraints`, `GpuColliders`,
`GpuContacts`, `GpuFixedMoves`.

## Drawing

The physics draws nothing. It says where the particles are, and others draw:

- `ParticleMeshSystem` gives each cloth and each rope a mesh and moves its vertices: on the CPU for the simulation, with a
  compute shader (`ParticleVertexWriter`) for the effects. A rope is drawn as a tube around its particles
  (`ParticleSurfaces`), whose rings each begin as near as they can to where the one before does (parallel transport):
  otherwise its sides would turn around it;
- `LooseParticleSystem` lists an instance of a sphere for each loose particle in `InstancedMeshes`, which the renderer
  draws without an entity for each. The more particles an object has, the fewer triangles its spheres have;
- the constraints, the particles that collide and the colliders are shown with debug lines, from what `PhysicsState`,
  `PhysicsColliders` and `PhysicsEffectsState` publish.

## Limits

- Numbers are floats: keep what is simulated within a few hundred meters of `PhysicsSettings::Origin`.
- A particle that goes further than a solid is thick in one substep goes through it. A plane is never crossed.
- A tall pile sinks a little into itself: it takes more substeps.
- Nothing unties a cloth that went through itself, as when a collider pushes it further than it can reach. *Make again*
  in the inspector does.

## Changing it

- `Tests/Unit/ParticleSolverTests.cpp` compares the motion with the physics that it stands for: a fall, a spring, a
  slope, a bounce, the momentum, the energy. The tests of the effects are in `Tests/Gpu/`.
- After a change to the contacts run the disabled tests `*ClothThroughItself*` too (`VishengineGpuTests
  --gtest_also_run_disabled_tests`): they count how many times a cloth goes through itself. They take minutes.
- `VishenginePhysicsBenchmarks` times a step on a pile, on a free fall and on cloths over a pile, in Release. Look at
  all of them: what makes one faster can make another many times slower.

**A new kind of solid** is a struct in the variant `SolidShape` (`Physics/Colliders/Solid.h`). What does not know it yet
does not compile, except its distance in `ParticleColliders.glsl`, and the component with its function of
`PhysicsFactory` and its place in `SceneColliders`.

## Sources

- M. Macklin, M. Müller, N. Chentanez, T. Kim, *Unified Particle Physics for Real-Time Applications*, 2014: contacts,
  friction, solving all at once.
- M. Macklin and others, *Small Steps in Physics Simulation*, 2019: substeps instead of iterations, the limit on leaving
  an overlap.
- M. Müller, [*Ten Minute Physics*](https://matthias-research.github.io/pages/tenMinutePhysics/), 15 and 16: cloth that
  does not go through itself, on the CPU and on the GPU.
- C. Ericson, *Real-Time Collision Detection*, 2005: nearest points, trees of boxes.
