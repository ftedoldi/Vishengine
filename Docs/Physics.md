# Physics

The particle physics of the engine: XPBD (extended position based dynamics) with substeps, written here, on the CPU
(`ParticleSolver`) and on the GPU (`GpuParticleSolver`). This file keeps the reasons, the measurements and the references;
the code keeps only what is needed to read it.

## ParticleSolver

### A step

A step is divided into substeps, and in each of them:

1. the particles move freely, with their velocity and the gravity;
2. every constraint moves its particles once, as much as it needs to be satisfied, weighed by their masses and its
   compliance; then every contact, the same way: two particles that overlap are pushed apart, a particle under a plane is
   pushed back above it, one in a solid is pushed out of it;
3. the velocities become what the particles really did: the free motion, plus what the constraints added to it. Of the push
   of a contact, only the part that stops what the two were coming closer by in this substep, and a little more: the rest
   takes them out of an overlap that was already there (left by a hard impact, by a plane put on them), which moves them but
   is not a motion. Counted as one, a few centimeters of overlap are many meters per second (overlap / substep): measured, the
   spheres of a pile hit at 36 m/s were thrown back up at 30 m/s, again and again;
4. the contacts of the substep set the velocities along their normals: as fast as the restitution says, and no faster.

**Constants** (`Shaders/GlslShaders/Particles/ParticleConstants.h`, which both solvers, the shaders, `ParticleObjects` and the
tests include: each number is written once). `VE::GravityLimits` makes of them, with the gravity and the time, the distances and
the speeds that both solvers use:

- `LeavingSubsteps`: leaving an overlap that was already there may add as much speed as the gravity gives in these many
  substeps (0.26 m/s with 10 substeps). Some is needed: the spheres of a pile at rest overlap a little, the more the
  taller the pile, because each contact is solved once in a substep, and what holds them up is the push out of that
  overlap. Measured on a column of 20 spheres: with none it sinks into itself by 43 cm, with 16 by 7 mm. More is not:
  with 60 the spheres of that column, hit at 35 m/s, come back up at 1.8 m/s, with 250 at 14 m/s, and with no limit they
  never stop.
- Restitution threshold: impacts slower than what the gravity adds in a couple of substeps do not bounce. Otherwise a
  particle at rest on the floor, which the gravity pushes into it at every substep, would bounce up a little every time.
- `SamePlaceDistance`: closer than this, two particles have no direction to be pushed apart along; they are taken apart
  up, where a floor leaves room (a plane put over a pile leaves the spheres of each column at the same point).
- `NextToEachOther`: in units of `SelfDistance`, at rest, the particles of a self object that are next to each other:
  the ones at that distance and a rounding beyond, as the particles of a cloth along its threads.
- `SelfTravelShare`: 0.2, from Mueller, Ten Minute Physics 15, "Self-collisions": maxVelocity = 0.2 × thickness / dt.

**Friction** is part of step 2: a contact that pushes also takes back what its two sides slid along each other in the
substep, all of it or as much as the friction times its push (Coulomb). In the positions, as the push: what is at rest on a
slope stays where it is, while taking the speed away afterwards would let it go down by what the gravity moves it in a
substep, every substep (1.6 cm/s). It is the friction of Macklin et al., "Unified Particle Physics for Real-Time
Applications", 2014, with one coefficient for static and kinetic friction: within the hold (friction × depth, which stands
for the normal force) the whole slide is undone and the sides stick; beyond it, the hold along the same direction, and
they keep sliding by the rest. `ContactSubstep::FindSlideTakenBack` and `SlideTakenBack` of `ParticleColliders.glsl` are the same.

**Leaving an overlap.** Of the push of a collider, the part of the overlap that the particle made in the substep, by its
motion, is stopped. The rest was already there: it only moves the particle out, by no more than a set travel in a
substep, as the largest speed at which an overlap is left in Macklin et al., "Small Steps in Physics Simulation", 2019,
eq. 10.

**Velocities.** Step 3 is usually written (now - before) / substep. Here it is the velocity plus the corrections / substep,
which is the same but precise: subtracting two nearly equal positions, and dividing by a substep of a thousandth of a
second, would make the rounding of the positions a thousand times larger (measured: the momentum drifted by 0.1% in 3
seconds).

### Constraints by color

The distance constraints are solved by color: each has one, and no two of a color move the same particle (graph
coloring), so that none of a color sees the corrections of another of that color. They can then be solved in any order, or
all at once, by several threads or on the GPU, with the same result. Color after color is still one after the other, as
XPBD wants.

A constraint takes its color when it is added, the first that is free at both its particles (a `uint64_t` of taken colors for
each), and gives it back when it is removed: nothing is colored again, and the indices of the others stay. A fixed particle is
moved by nobody, so it takes no color: a thousand ropes that hang from one point are one color. A constraint between two fixed
particles has none (`NoColor`) and is not solved. A rope has 2 colors, a cloth 13 (12 constraints move a particle in its middle).
There are 63: a constraint beyond them is `SerialColor`, and those are solved one after the other, never at once.

Measured, one thread, 10 substeps, against solving them in the order they were added: a cloth of 40,401 particles (240,000
constraints) 27.5 to 18.7 ms, 100 cloths of 441 the same. 2000 ropes of 20 segments: 8.0 ms before, and 4.3, 5.9 or 7.3 after, the same
within a build and different from one to the next: not understood, do not compare ropes across builds.

The pairs of particles that may touch have colors in the same way (`ColoredPairs`), new ones in each step, since each step finds other pairs.

Each color is solved by several threads: see "Several threads".

### How much a rigid constraint stretches

It is solved once in each substep, so under a force it stays stretched by about what that force moves one particle in a substep
(force × substep² / mass of the particle): the lighter the particles and the fewer the threads that carry the load, the more.
Measured on the default cloth (2 m, 21 × 21 particles, 0.5 kg) after 10 seconds: held by two corners, the threads at the corners
are 7.6% longer with 10 substeps and 2.5% with 20 (17.6% and 6.8% at the bottom of the first swing); held by its whole edge, 1.3%
and 0.3%. The way out is more substeps, fewer and heavier particles, or more pins, not a stiffer constraint: it is already rigid.

### Data

The solver knows nothing about the scene: the particles are not entities, but rows of flat arrays (`ParticleArrays`), one
for each property, addressed by their index. The loops then read contiguous memory, the arrays can go to the GPU as they
are, and the objects of the scene that are made of particles keep the ranges of theirs. The ranges of the removed objects
are given to the next ones: the others never move.

The parts: `ParticleArrays` holds the particles; `ContactFinder` finds the pairs of a step, and `ContactSolver` solves the contacts in its
substeps: the pairs (`PairContactSolver`), then the planes (`MovingPlanes`) and the solids (`MovingSolids`) with
`ColliderContactSolver`; `DistanceConstraintSolver` solves the distance constraints, which `ColoredConstraints` keeps with their colors.
`ParticleSolver` adds and removes, and runs the substeps. What solves is given the particles as a view, `SubstepParticles`: its `Move()` is the
one place that moves a particle and leaves a fixed one alone. `ContactFinder` is made of parts too, one for each job (see below).

The positions are floats, relative to the origin of the solver: keep the particles within a few hundred meters of it. Far
from it, a slow particle moves less than the smallest step of a float in a substep, and stops (see `ParticleSolverTests`).
Measured, at 10 cm/s for 10 s: 0.7% off at 100 m, 10% at 1 km, stuck at 10 km. Doubles were not chosen: the GPU is slow with
them, and the renderer is in floats anyway.

### Contacts

The contacts are found once for each step, not for each substep: the pairs of particles that may touch during the step,
given where each is going, from a `SpatialHash`. In the substeps only those pairs are checked, and pushed apart if they
overlap.

Only the particles that have something to touch are searched: the ones of an object that does not collide with itself, as
a cloth, only where another object is, and never among themselves.

Where a particle is going: straight, at the velocity it has when the step begins, or less far if a plane or a particle on
its way stops it. A particle that an impact throws elsewhere during the step may miss, for the rest of that step, the ones
it was not going to meet: it is then taken out of them, slowly.

A column that lands fast went through itself by 5.4 m before a particle that may be stopped on its way ("stoppable", below) was
looked for all along it.

Known limits, besides that one: the contacts are checked at the end of each substep, so a thin particle that crosses a sphere
within one (2 cm thick at 120 m/s, through a sphere of 10 cm) may go through it.

The velocities along the normals are set after the push (step 4) because the push divided by the substep is not a speed: without
it, two particles that start 4 cm into each other fly apart at 24 m/s.

Friction holds a heap together: spheres let go in a block make one 1.01 m high of the 1.25 of the block (0.65 on the GPU, where a
pile is softer), and a single layer without it.

**When the search changes, measure the three scenes it was tuned on**: a pile at rest, a block in free fall, a cloth moved fast alone
and through a pile. Each was once 10 to 100 times slower with a search that the other two liked. Release, one thread, 10 substeps:

| Scene | A step |
|---|---|
| 1000 loose spheres at rest in a pile | 0.60 ms, of which about 0.4 finding the pairs |
| the same in free fall at 82 m/s | 0.34 ms, the same at any speed |
| a cloth of 441 particles (2400 constraints), alone or over a floor | 0.18 ms, the same when it is moved by 2 m in a frame |
| the same swept through a pile of 216 spheres | 1.3 to 2.3 ms in the worst frame (before the colors) |

Finding the pairs is nearly all `SpatialHash::ForEachNear` (27 cells for each particle): the test of a candidate must reject the far
ones before any division or square root (0.55 to 0.43 ms), and the empty slots must be skipped before they are remembered (0.47 to 0.34).

### Finding the contacts (ContactFinder)

In stages, one after the other. Each part keeps its scratch memory from step to step and knows none of the others: `ContactFinder` gives
what one found to the next.

| Part | Its stages |
|---|---|
| `ContactCandidates` | 1 and 2, given to the others as `SearchedParticles` |
| `StoppableParticles` | 3 |
| `ParticlePaths` | 4 and 5 |
| `ContactFinder` | 6 |
| `SelfPairFinder` | 7 |

1. the particles with a radius, and how far each goes in the step;
2. of those, the ones that have something to touch: all the ones that collide with everything, and the ones of an object
   only where another object is (sort and sweep along X of the boxes the objects sweep). A cloth waved in the air has
   nothing to touch: looking along the whole path of each of its particles took all the time of the step (measured: from
   8 to 50 ms, and to 3 seconds next to a pile, for a cloth of 441 particles moved by 2 m in a step, in Debug);
3. what each of them does: it stays nearly still (less than a quarter of the largest radius), goes straight, or may be
   stopped on its way by a plane, a solid or a nearly still particle (stoppable). A stoppable particle is then anywhere
   on its path for the rest of the step, and the ones behind it run into it; what runs into it may be stopped by it too;
4. what most of them do (the common motion): the median of each coordinate, of the particles that collide with everything
   when there are any, since they are the ones that look for each other. Their paths are seen by who goes that way: a
   pile at rest is at rest, and so is a block that falls together, however fast; only the particles that do something
   else go far, and only they cost more. With the fastest speed of all instead, a single fast particle made every pair of
   the scene one to check (measured: 216 particles in free fall, from 0 pairs to all the 23220 in 5 seconds, and from 1.4
   to 18 ms for each step). Seen by a cloth swept over a pile at rest, every particle of the pile would have a long path;
5. the points of their paths, in two `SpatialHash`: of the ones that collide with everything, and of the ones of the
   objects (next to a particle of a cloth there are the others of the cloth, all along their paths, and it has nothing to
   do with them). A slow particle is one point, in the middle of its path; a fast one several along it, a radius of the
   largest particle apart, up to 256. A stopped particle falls behind the others: seen by them, it goes back by what most
   do, so it also has points along that, up to 8 for each point of its path;
6. the pairs that touch going straight, each found once, then the ones that touch only if one of the two is stopped
   (found from the stoppable particles, which become more as they are found: see "Several threads"; never with a still one, which is where it
   was wherever the other stops);
7. the pairs of the particles of an object that is kept out of itself, among themselves (below).

Nearly all the time goes in the test of a candidate, which is why it reads the arrays where they are and is `inline`. With the second
particle copied into a structure first, a step cost 0.80 ms instead of 0.77 for the pile at rest and 0.33 instead of 0.29 for the block in
free fall (2026-12-22, 1000 spheres, Release, the results the same to the last bit).

`TouchGoingStraight` works in coordinates around the second particle, not of the world: far from the origin the
difference of two near positions is exact, a position plus a motion is not. The comparison is exact enough because the
touching distance has the slack in it (what the gravity adds in the step, millimeters).

### Objects kept out of themselves (SelfDistance)

`ParticleCollision::SelfDistance`, for an object whose particles do not collide with each other: the ones that are further
than this when the object is at rest (where they are when they are added) are kept this far from each other all the same.
The others, which are next to each other in it, are left to what links them. A cloth that does not go through itself: its
threads are not there, only its particles, so this is as long as a thread, or a particle goes through the square that four
others make.

Their particles are looked for on their own, among the ones of that object: the pairs that are near when the step begins,
within what a particle may travel in it. Mueller takes the pairs closer than what a particle travels in a step; here that
is added to how far they are kept, so that the pairs that touch are found with any number of substeps. They may travel little: nothing looks for what a particle of such an object meets
on its way in a substep, and two that are across each other stay so, so they are kept from going far enough to get there.
In three ways, as M. Mueller does in Ten Minute Physics 15 for the first, and as "Small Steps in Physics Simulation"
(Macklin et al., 2019, eq. 10) for the third:

- their velocity is cut when a substep begins (`VE::Particle::SelfTravelShare`): 12 m/s for 10 cm and 10 substeps in a
  step of 1/60 s, and the more the substeps the faster;
- what holds the object carries it as a whole when it goes faster than they can follow (`CarryParticles()`, as
  `ParticleObjects` says);
- out of a collider they are in they come at that speed, not at once.

What the constraints and the other particles move them by in a substep is not limited.

Measured on a cloth of 121 particles that hangs by two corners and folds onto the floor: two of them get within 0.89 of the
distance they are kept at, for a moment, while it falls (0.65 on the GPU, which is softer: see `GpuParticleSolver`), and are
at it when the cloth lies, on both. Before the velocities were cut, with the pairs looked for where each particle was going:
0.16, what holds the particles of an object together turning them during the step.

How often an object goes through itself is measured by the disabled tests `*ClothThroughItself*` of `GpuPhysicsSystemTests.cpp`: run them
after any change to the contacts. Before the three ways, a cloth dragged at 12 to 48 m/s went through itself 7 to 19,000 times and one
whose entity jumped about 1000, and stayed knotted; with them none, in the nine scenes, on both solvers. None of the sources that
were read unties a cloth that is across itself. A rope that heaps up on the floor (`Rope::CollidesWithItself`, off by default) stays at 0.79 of
a segment from itself at the least on the CPU and 0.53 on the GPU, against 0.00.

The particles next to each other in the object are not kept apart this way, but left to what links them: kept apart too, at
the distance they are at rest, the folds of that cloth never came to rest (between 0.6 and 0.96 of the distance), the
contacts undoing what the constraints did, and a step cost twice as much.

### Moving particles and colliders

- `MoveFixedParticle`, `MovePlane`, `MoveSolid`: the target is reached during the next step, a part in each substep, so what
  they hold or meet gets their motion (a floor that rises throws what is on it; a solid also carries what lies on it, as
  much as the friction holds). A plane turned by more than a right angle is put there at once.
  The whole motion of a frame happens in its first step. Pulling a rope by 5 m in a step is 300 m/s: it flies, as a real one would.
- A step that moves nothing (no time, or no substeps) forgets where the fixed particles were sent, and so does removing them: who
  holds them sends them again before each step. Kept, the moves would pile up, and one would move what takes a freed place.
- A plane that moves faster than a sphere is thick in a substep (120 m/s for 10 cm) launches too fast and scrambles a pile: measured
  124 m/s for a floor at 90.
- A solver with nothing to simulate still makes its step for the colliders: a floor that moved before the first cloth came is where it
  was moved to, and not still on its way, which would throw the cloth at the speed of that whole way in one step.
- `SetPlanes`, `SetSolids`, `SetPosition`: put there at once. The particles that are then inside a collider are taken out of
  it, not thrown; what a fixed particle moved with `SetPosition` holds is jerked there in the first substep, and stopped.
- The solids are looked for where the particles are, not along their way: a particle that goes further than a solid is
  thick in a substep goes through it. A plane, which has no other side, never lets that happen.
- `CarryParticles` moves the particles as a whole, with their velocities turned: not a motion, nothing is pushed, pulled
  or met on the way. For an object whose entity jumps, or goes faster than the object can follow: as the teleport of the
  cloths of NvCloth and of Unreal ("transform positions and velocities and thus keep the simulation state, just translate
  it to a new pose").

### Several threads

`ParticleSolver` is given the `ThreadPool` of the engine, or none. The loops that threads share go through
`VE::ThreadUtils::ForEachChunk`: the elements are divided in chunks, and each thread takes the next chunk until there are none.
**The motion is the same to the last bit with any number of threads**, and without a pool (`ParallelParticleSolverTests`): in a
shared loop no chunk writes what another one reads or writes, and where the chunks begin does not depend on the threads.

A thread that sleeps takes tens of microseconds to wake up, and a loop on 8,000 particles lasts 12. So a chunk is large, and a
loop of a single chunk stays in the thread that calls it. A thread that has just finished a loop waits awake for the next one for 30 µs.

**What starting a loop costs** (2026-12-23, 8 threads, a chunk of 2 µs for each, so 2 µs would be perfect). Threads used to join
a loop, and to leave it, through the mutex of the pool, one at a time, and who started it slept until the last one left:

| The threads are | Through the mutex | Now |
|---|---|---|
| Awake: the next loop comes at once | 8.0 µs | 2.7 µs |
| Asleep: the next loop comes after 1 ms | 25.7 µs | 19.1 µs |

Now a worker counts itself, then reads the job; who started the loop takes the job away, then waits until nobody is counted.
Either the worker finds no job, or it is waited for. The mutex is left for sleeping and waking. A pointer that threads read without a lock is
an exception to the rules of the project, kept for these numbers.

**The loops over the particles** (`_integrate`, `_updateVelocities`): each particle is written by itself, in chunks of 1,024.
Ryzen 7 7745HX, Release, 10 substeps, 8 threads, milliseconds of the whole step (2026-12-23), by the size of these chunks and of the
ones of the colliders (below):

| Scene | 8,192 | 4,096 | 2,048 | 1,024 |
|---|---|---|---|---|
| 8,000 free particles | 0.17 | 0.12 | 0.09 | 0.06 |
| 8,000 spheres in a pile | 2.23 | 2.03 | 1.98 | 1.86 |
| 10 hanging cloths | 0.66 | 0.67 | 0.61 | 0.54 |
| 100 hanging cloths | 3.99 | 3.92 | 3.86 | 3.89 |

While the contacts between particles were still solved in one thread, 8,192 was the best: see "What a loop leaves behind". So the sizes are
to be measured again when a loop begins or stops being shared.

**The constraints** (`DistanceConstraintSolver`): the ones of a color are a loop, the colors go one after the other, and the serial color stays in one thread. Two
constraints of a color may hold onto the same *fixed* particle: it is not written, not even with a correction of 0, which would be
two threads that write the same place. Milliseconds for all the substeps of a step, in chunks of 256 constraints:

| Hanging cloths of 441 particles | 1 thread | 2 | 4 | 8 | 8, through the mutex |
|---|---|---|---|---|---|
| 1 (2,440 constraints, less than a chunk for each color) | 0.15 | 0.15 | 0.15 | 0.15 | 0.16 |
| 4 | 0.60 | 0.41 | 0.32 | 0.33 | |
| 10 | 1.52 | 0.95 | 0.57 | 0.41 | 1.22 |
| 100 (244,000 constraints) | 15.1 | 8.7 | 4.7 | 2.6 | 4.0 |

Chunks of 128 and of 512 are within a few percent for 100 cloths; 128 makes a single cloth slower, 512 makes 10 cloths slower.

**The planes and the solids** (`ColliderContactSolver`): each particle is pushed by itself. What touched is written in a list for
each chunk, not in a single one, and `SolveVelocities()` gives each list to a thread: a particle is in one chunk only, so its
contacts are in one list, in order. A chunk is 1,024 *checks* and not a number of particles: a particle is checked against
every plane (1.6 ns) and every solid (about 7 ns for a sphere, counted as 4 planes). Milliseconds of `Solve()` in a step:

| Scene | 1 thread | 2 | 4 | 8 |
|---|---|---|---|---|
| 8,000 spheres in a pile, a floor | 0.22 | 0.12 | 0.08 | 0.05 |
| 8,000 spheres, a floor and 20 solid spheres | 10.5 | 5.6 | 2.9 | 1.7 |
| 100 hanging cloths, a floor below them | 0.82 | 0.46 | 0.24 | 0.14 |

Lists that begin on their own cache line were tried, and give nothing here.

**What a loop leaves behind.** Before the pairs were shared, small chunks for the floor made that loop faster and the step of the pile
of 8,000 spheres slower (6.4 to 7.0 ms): the loops that stayed in one thread took twice as long, because the particles were now in the
caches of the other cores. A loop is worth sharing when the step gets faster, not when the loop does.

**Finding the contacts** (`ContactFinder`): each chunk writes what it finds in lists of its own, and the lists are joined in the order of the
chunks (`VE::ThreadUtils::CollectFromChunks`), so the pairs come out in the order they had with one thread. Nothing that a search
reads is written while the threads search: that a particle may be stopped is written in the lists too, and noted when they are joined.

- *The pairs that touch going straight*: a search from each particle, which reads the two `SpatialHash` and nothing else.
- *The pairs that touch if one of the two is stopped*: each search may add particles to search from. In waves: the particles that a wave
  finds are searched from in the next one, as the layers of a pile that lands, from the floor up. The pairs are sorted and taken once
  at the end, so it does not matter which wave found them.
- *The pairs of the same object*: first the `SpatialHash` of each object, then a search from each particle of all of them,
  so that one large cloth is shared as well as many small ones.
- *What the colliders may stop*: in chunks of 1,024 checks, as for their contacts (`VE::ColliderChecks`).

A particle with several points is found several times: each chunk remembers the last search that found each particle. This is a number
for each particle in each chunk, so there are at most 64 chunks. The waves of a step number their searches one after the other, so these
numbers are cleared once and not in each wave: the step in which 8,000 spheres land went from 4.1 to 3.7 ms. When particles have several
points the search before the waves clears them too: numbering that one as well, to clear once in the step, was tried and gives nothing (8,000
spheres at 25 m/s onto 1,728, 8 threads, mean step: 15.1 to 15.2 ms, and 14.9 to 15.1 as it is). Milliseconds of `Find()` in a step, the
slowest and the median one:

| Scene, from when it falls | 1 thread | 2 | 4 | 8 |
|---|---|---|---|---|
| 8,000 spheres land in a pile | 17.2 / 4.4 | 8.8 / 2.5 | 5.4 / 1.4 | 3.0 / 0.97 |
| 20 cloths land on 8,000 spheres | 84.3 / 10.3 | 44.3 / 7.4 | 24.5 / 4.6 | 15.3 / 2.2 |
| 8,000 spheres on 20 solid spheres | 37.7 / 29.5 | 18.9 / 15.9 | 11.5 / 9.4 | 5.7 / 5.3 |

**The slowest step is the search for what may be stopped**: 13 of the 19 ms of the step in which the spheres land, 69 of 96 with the
cloths, and nothing once they are at rest.

**The contacts between particles** (`PairContactSolver`): a pile is a single group in which everything touches something, so the pairs
have colors, as the constraints. When the step begins each pair takes the first color that is free at both its particles; a fixed
particle takes none and is not written; the pairs beyond 63 colors are solved in one thread. Then color after color, in
chunks of 256 pairs, each with its own list of what touched, which `SolveVelocities()` goes through in the same way. The colors are always
used, also without threads: otherwise the order of the pairs, and so the motion, would depend on them.

Box2D v3 (E. Catto, "SIMD Matters", 2024) and Jolt (`LargeIslandSplitter`, after Chen et al., "High-Performance Physical Simulations on
Next-Generation Architecture with Many Cores") do the same: the first free color, a bit for each color or body, fixed bodies left out. Box2D
keeps the colors from a step to the next. Here they are given again: all the pairs of a step are new, and it takes 0.07 ms for 22,800 pairs
and 0.5 for 164,000, in one thread.

Milliseconds of the pushes, for all the substeps of a step, and of the whole step:

| Scene | | 1 thread | 2 | 4 | 8 |
|---|---|---|---|---|---|
| 1,000 spheres in a pile (2,700 pairs) | pushes | 0.25 | 0.20 | 0.20 | 0.20 |
| | step | 0.84 | 0.60 | 0.49 | 0.44 |
| 8,000 spheres in a pile (22,800) | pushes | 2.26 | 1.35 | 0.85 | 0.56 |
| | step | 7.34 | 4.26 | 2.72 | 1.80 |
| 100 cloths kept out of themselves (164,000) | pushes | 2.31 | 1.42 | 0.78 | 0.46 |
| | step | 34.4 | 19.8 | 11.3 | 7.3 |

The order of the contacts changed, so the motion did, in its details. Compared on columns of 8, 20 and 50 spheres, heaps of 216 to 8,000 and
boxes filled with 648 to 24,000: as high, and as deep in each other, as before. A column is now the same to the last bit whether its spheres
are numbered from the floor up or from the top down, which it was not. What was wrong is still wrong: a column of 50, or a box filled 36
layers high, sinks into itself. It takes more substeps: the column, of 9.9 m, is 7.2 m high with 10, 8.5 with 20, 9.5 with 40, 9.8 with 80.

The cloths kept out of themselves are as before too. A box moved by hand through a hanging cloth, 32 different walks for each speed (the scene of
`ABoxMovedAroundInIt`): how many times a particle went through its cloth, on average, and in how many walks it never did. A single
walk says nothing: the one of the test, at 3 m/s, went from 0 to 26 times.

| A move takes | Before the colors | With them |
|---|---|---|
| 30 frames (up to 3 m/s) | 1.6, never in 25 | 2.0, never in 26 |
| 12 frames | 4.5, never in 17 | 3.7, never in 22 |
| 6 frames | 6.1, never in 11 | 6.9, never in 13 |
| 3 frames | 22.3, never in 3 | 28.7, never in 1 |

**What it all gave.** Milliseconds of the median step with 8 threads, as the loops were shared one after the other:

| Scene | Before, 1 thread | Particles | + constraints | + colliders | + search | + pairs |
|---|---|---|---|---|---|---|
| 8,000 spheres in a pile | 6.4 | 6.4 | 6.5 | 6.4 | 3.7 | 2.0 |
| 100 hanging cloths | 18.5 | 17.9 | 5.0 | 4.1 | 4.0 | 4.2 |
| 20 cloths on 8,000 spheres | 36.8 | 37.5 | 36.1 | 35.9 | 13.0 | 8.2 |

What is left in one thread: choosing who searches (`ContactCandidates::Choose()`, 1.0 of the 4.2 ms of the hanging cloths), building the
`SpatialHash` of the paths (0.2 ms for 8,000 spheres), joining the lists, and giving the colors.

**Where Windows puts the threads.** A core of this computer runs two threads, which slow each other down. 8,000 spheres and
20 solids take 1.8 ms with 8 threads when each has its own core (`SetProcessAffinityMask`), and from 1.8 to 2.8 when Windows
chooses, the same during a run and different from one to the next. Not changed in the engine. To compare two versions, use one thread for each core.

## GpuParticleSolver

The `ParticleSolver` on the GPU: the same substeps, in compute shaders, with the particles and the constraints in GPU
buffers. Its interface is the one of `ParticleSolver`, so that who uses both does it the same way. What differs: the
positions are on the GPU, and reading them (`ReadPositions`) waits for it. It needs the `GpuDevice` from when it is
made to when it is destroyed.

It is tested against the solver on the CPU, which is tested against the physics: the same scene on both, and the particles within
1e-4 m (measured: 2.7e-5 at the most, 40 m from the origin). The two round differently and the motion makes the difference grow
(1.5e-6 m after 10 steps of a hanging cloth, 1e-4 after 60): compare for a short time, a long comparison fails without any bug. What
several particles do when they touch each other is not compared, because the two solve it differently (see "Jacobi contacts"): it is
tested against the physics on its own, and only a contact of two particles alone against the CPU.

### Parts

As the CPU solver, it is split by the data each part owns, and runs them in turn; they do not know each other, and the
data goes in as references and spans:

- `GpuParticleBuffers`: the buffers of the particles, with what the CPU knows of them, `GpuParticleMirror` (no GPU in it: it also packs
  the particles as the shaders read them);
- `GpuConstraints`: the distance constraints, sorted by color on the GPU, and their shader;
- `GpuColliders`: the moving planes and solids, their buffer, and the trees of the meshes (`GpuTriangleTrees`);
- `GpuContacts`: the regions, the grid and the contacts between particles, with their shaders and buffers. `CollidingObjects` counts the
  objects by how they collide, and tells it whether any two particles can touch;
- `GpuFixedMoves`: the fixed particles that go somewhere during a step, with their shader;
- `GpuStepUniforms`: the values of a step that the shaders share, from the settings and the time;
- `GpuParticleConstants.h` and `ColliderConstants.h`, beside the shaders: how the links of a particle and the colliders are laid
  out in their buffers, for the parts and for the shaders. The bindings are in `Common/Bindings.h`, the size of a workgroup in
  `Common/ComputeGroups.h`. All of them are read by C++ and by GLSL: what the two write in another way is in `Common/CppWords.h`.

`GpuParticleSolver` adds and removes, fills the step uniform buffer and runs the substeps. The contact shaders reuse the
bindings of the constraints and of the fixed moves, so the solver binds everything again after them.

### A substep

1. The fixed particles that are being moved go a part of their way, and the others move freely (`ParticleIntegrate.glsl`).
2. The distance constraints are solved, a dispatch for each color: the ones of a color move different particles, so they
   are solved all at once (`ParticleConstraints.glsl`). The ones of the serial color, a dispatch each.
3. The planes and the solids push the particles out of them, and the velocities become what the particles did
   (`ParticleVelocities.glsl`, `ParticleColliders.glsl`).

So a step is substeps × (colors + 2) dispatches, however many the objects are. Measured: 0.46 ms for 240,000 constraints
that take 19 ms on a thread of the CPU, and 0.32 ms for a single cloth of 441 particles, which takes 0.18 there.

When any two particles can touch (two objects that collide, or particles that collide with everything), step 3 is
replaced, with two more dispatches in each substep:

- 3a. the particles that collide are put in a grid, where each finds the ones near it (`ParticleGrid.glsl`,
  `ParticleCells.glsl`);
- 3b. each particle is pushed out of the ones it overlaps, then out of the planes, and its velocity becomes what it did
  (`ParticleContacts.glsl`);
- 3c. the contacts set the speeds along their normals, as the restitution says (`ParticleContactVelocities.glsl`).

And two dispatches in each step, when there are objects that collide: which of their particles have something else to
touch in the step, where they are going (`ParticleRegions.glsl`). The others, as the ones of a cloth with nothing near
it, are not put in the grid and look for nothing. Measured: 1000 cloths of 441 particles that lie apart take 5.2 ms, 12.5
when all of their particles look, and 3.4 when the cloths do not collide at all.

### Jacobi contacts

The contacts are not solved as on the CPU, color after color, each from what the ones before it left (Gauss-Seidel):
every particle is pushed at once, from where the others were before any was (Jacobi), which is what many invocations can
do without waiting for each other. A particle between several others would then be pushed by each as if it was the only
one, and go too far: so a contact pushes by 1 / the most contacts that either of its two particles had in the substep
before (the crowding, `ParticlePairs.glsl`). The same for the two, so that what one gets the other gives: the momentum
does not change. The price: a particle that lands on a pile is stopped over a few substeps, not in one, and a pile is
softer than on the CPU.

Also unlike the CPU, the contacts are looked for where the particles are in each substep, not along their way during
the step. Two particles that go through each other in a substep (faster than their size in it: 120 m/s for spheres of
10 cm with 10 substeps) miss each other.

Leaving an overlap that was already there counts as a motion for the sum of the pushes on a particle, up to a limit (`LeavingLimit`),
not for each push as on the CPU. With the limit on each push a column of 20 spheres sank to 2.16 m of 3.9; now it stands at 3.885 (3.894 on
the CPU), and a column of 50, which on the CPU sinks to 7.2 m of 9.9, stands too, going up and down by a few centimeters for some
seconds.

What is worse than on the CPU, measured: a cloth that folds on the floor gets to 0.65 of the distance it is kept out of itself at while it falls,
instead of 0.89; a column of 8 that lands at 20 m/s goes 14.7 cm into itself for a moment instead of 10.4; a column hit at 36 m/s comes back
up at 2.3 m/s instead of 1.4.

What a pile does is not the same from a run to the next in its last digits: the order of the lists is the order in which the GPU
happened to run, and the pushes are added up in that order. Test what a pile does (at rest, not in the floor, not in itself), never
where each sphere is.

### Crowding (ParticlePairs.glsl)

How crowded the contacts of a particle are: how many times too far they push it out of the deepest of them, together. All
the particles are pushed at once, each contact as if it was the only one: a particle that several push the same way would
go that many times too far, so each of its contacts pushes by 1 / this. 1 for a contact alone, or for two on opposite
sides, as the ones of a sphere in a column; 2 for the sphere that lies as deep on three others. A contact counts for how
deep it is, of the deepest: the many that barely touch, as the particles next to each other in a cloth that is kept out
of itself, count for nothing, and do not make the one that matters push less (measured on a cloth that hangs and folds on
the floor: counted each as one, its particles stayed at 0.44 of the distance they are kept at, of 0.96 on the CPU). The
normals of the first 16 contacts are remembered; the ones beyond count as if they pushed along every other.

A particle with several contacts is half as crowded again: its contacts push by two thirds. Pushed all at once, the
contacts of a row of particles (a column) would otherwise hand the same error back and forth forever, each undoing what
the ones next to it did: with two thirds it is a third at the next substep. Measured on a column of 20 spheres: with 1 its
top never stops (0.2 m/s after 10 s), with 1.5 it is still after 3.

It is the averaging of Macklin et al., "Unified Particle Physics for Real-Time Applications", 2014, eq. 13 (what pushes a
particle is divided by how many contacts it has), with two differences, each measured against it on 2026-12-04:

- there each particle divides by its own count, so the two of a contact are moved by different shares, and the momentum
  is not kept (said of it by M. Mueller, Ten Minute Physics 16). Measured on 300 spheres that fall into each other with
  nothing else: their momentum changed by 12 kg m/s of 76 in a second. Here the two share the larger of their two numbers,
  and it is kept to 1e-4;
- a contact counts for its depth and for where it pushes, not for one. Counting each for one, shared the same way, passes
  every test too, but a cloth that is carried under a floor then goes through itself as it comes out (3 to 36 times in
  `*ClothThroughItself*`, none with this).

The factor of that equation above 1 pushes two spheres that touch only each other further than they overlap: 1.5 broke
nine tests.

### Measurements of the contacts

- Spheres in a pile: 64,000 take 8 ms a step, against 131 on the CPU; 1000 take 2.2, against 1.4.
- 2026-12-04, a block of spheres let go a little apart, which falls into a heap, at its slowest: 64,000 take 3.3 ms
  (51 ns each), 512,000 take 42 (81 ns), a million 156 (156 ns). Each costs more when they are many, up to three times:
  not the four of half a million measured before (243 ms), on a pile that is not written down. Of a step of half a
  million, making the grid is a twentieth, the contacts six tenths, and their velocities three: both look into 27 cells
  for each particle.
- Finding the slots of the cells by wrapping them around instead of hashing them, so that cells that are near are near in
  memory, is slower (49 ms for 42), as the heap is larger than what wraps.
- Since then the shader of the velocities goes through the particles that the one of the contacts found, which lists
  them (`ParticleMoved.glsl`), instead of looking into the cells again: 64,000 take 2.6 ms and 512,000 take 33, a fifth
  less. A million take as long as before: in a heap that tall the spheres at the bottom are pressed into more than the 16
  that are listed, and are looked for again (134 ms when they are not, which is wrong).
- Not tried: the grid sorted by cell with the particles in that order, and a list of the particles near each, made once
  in a step (Green, Hoetzlein, Flex, Mueller).

### Measurements against the CPU

Release, 10 substeps, one step, with a wait for the GPU at the end, on an RX 9070 XT with OpenGL. **Not measured again with Vulkan.** The first
measure after the shaders are made is slower: warm up.

Default cloths (441 particles each) that do not touch, all on one solver, with what is needed to draw them:

| Cloths | CPU | GPU |
|---|---|---|
| 1 | 0.19 ms | 0.35 ms |
| 4 | 0.79 | 0.36 |
| 16 | 3.1 | 0.39 |
| 100 | 19.4 | 0.65 |
| 1000 | 207 | 5.3 |

- A step costs about 0.3 ms whatever it simulates, for its dispatches: the GPU wins from some thousands of particles.
- 1,500,000 constraints (a cloth of 251,001 particles): 1.8 ms, against 135 on a thread.
- The vertices of the cloths written on the GPU by `ClothVertexWriter`, instead of read back and moved on the CPU: for 1000 cloths the physics from
  7 to 3.4 ms and the meshes from 14 to 0.30; for 100 the meshes from 1.6 to 0.15.
- Cloths kept out of themselves, lying apart, against the same that go through themselves: on the GPU 1 cloth 0.86 ms for 0.37, 100 1.0 for
  0.71, 1000 14 for 5.6; on the CPU 1 cloth 0.46 for 0.19, 100 45 for 20. All their particles look around, with nothing to find while the cloth is flat.
- 1000 cloths and one sphere of half a meter far from them: 7.0 ms; 13 when a particle marked the regions as far as the largest radius
  beyond its own, which made nearly every cloth look around.
- `ParticleMoved` is written and read field by field: the whole struct made the cloths 17% slower.
- The list of the neighbors made once in a step from a grid sorted by cell, for the contacts too: an estimate of 33 to about 18 or 20 ms for 512,000
  spheres. It needs a margin, which the cloths have (their speed is limited) and the loose spheres do not, and rewrites the shaders of the
  contacts. **On hold**: only if the user asks, or a request of theirs needs it.

### Shaders of the contacts

- `ParticleCells.glsl`: the grid in which the colliding particles are looked for. Cubic cells hashed into a table, as in
  `SpatialHash`; the particles of a slot are a linked list: the table has the first, each particle the next.
- `ParticleRegions.glsl`: once in a step, which particles of the objects have something to touch. Space is divided into
  regions much larger than the cells, hashed the same way. Run twice: first every colliding particle marks the regions
  it may be in during the step with its group (the smallest and the largest group of each slot), then each particle of an
  object looks at what marked its regions. Two particles that may touch mark a same region. The particles that collide
  with everything always look, and so do the ones kept out of their own object.
- `ParticleContacts.glsl`: for each particle, the ones it overlaps push it away, then the planes and the solids, and its
  velocity becomes what it did; all at once, written to a second buffer. Leaving the overlaps that were already there is
  a motion only for what is left of the pushes together, and up to a limit. Together: what holds up a sphere of a pile is
  the little by which the push from below is more than the one from above, however large the two are. A limit: what an
  impact leaves overlapping is taken apart, not thrown.
- `ParticleMoved.glsl`: what the contacts leave of each particle to the velocities: its velocity, what the other
  particles moved it by, the speeds its contacts want, and the first 16 particles it touched, so that the second shader
  does not look into the cells again (as Flex and Mueller keep the neighbors of each particle: Macklin et al. 2014, Ten
  Minute Physics 15). Who touched more is looked for again.
- `ParticleContactVelocities.glsl`: the contacts set the speeds along their normals, with the other particles and then
  with the colliders, found again from where the particles were before the push.

### Constants of the GPU contacts

- **Regions** (`MinRegionSize`, `RegionSizeInRadii`, `ParticleRegions.glsl`): the particles of the objects that are near
  something else are told from the others in regions of at least 1 m, and never less than two of the largest particle,
  which then marks three along each axis at the most when it is slow. A particle is looked for as far as a region and a
  half from where it is when the step begins: what goes further in a step (90 m/s less the size of what it meets) may go
  through it. Larger regions: more particles look for what is not near them. Smaller: more regions for each particle to
  mark.
- **Leaving an overlap** (`LeavingShare`): of what leaving an overlap with a plane may add to the speed of a particle
  (`VE::Particle::LeavingSubsteps`), leaving the ones with other particles may add a quarter: what the gravity gives in 4
  substeps. A sphere of a pile at rest needs 1, whatever is above it (`ParticleContacts.glsl`). Measured on a column of 6
  spheres hit at 36 m/s: with a half they come back up at 3.9 m/s, with a quarter at 2.3, with an eighth at 1.2, but a
  pile of 768 then sinks into itself by a tenth of a sphere.
- **Grid**: two slots for each particle, so that few cells share one. The cell is as large as the furthest that two
  particles touch: two of the largest, or two of an object kept out of itself; the ones that touch a particle are in its
  cell or in the ones around it.
- **Translate** moves the particles on the CPU, where a sum of floats is the same as on the CPU solver, and sends them
  back: it happens when the origin changes, not at every frame.

### Buffers

- Positions: xyz and the inverse mass; velocities: xyz and the radius; corrections: what the constraints moved each
  particle by in the current substep. The previous positions are the ones before the last step: what is drawn is between
  the two.
- The contacts write the positions into a second buffer, and the two are swapped.
- The links: eight numbers for each particle, its group and what the grid and the contacts keep of it
  (`ParticleCells.glsl`).
- The constraints sorted by color, sent again when any is added or removed; a second buffer holds all of them in their
  places, for who draws them.
- The meshes of the solids: their trees one after the other, two vec4 for each node, and the corners of the triangles, in
  two storage buffers (bindings 8 and 9 of `ParticleColliders.glsl`). A mesh stays there once it is sent, until the solver goes.
- The values of a step that the shaders share (counts, substep, gravity, restitution, friction, grid sizes) are one
  uniform buffer, `GpuStepUniforms` / the `Step` block of `ParticleStep.glsl` (std140), written once in a step and bound for
  all the shaders. What changes within a step (`Progress`, `ReadCrowding`, `IsMarking`, `FirstConstraint`/`ConstraintCount`) is a
  `PushConstants` block of the shader, written before each dispatch (`GpuCommands::SetPushConstants`, see `Docs/Vulkan.md`). The constants are GLSL `const`s with a `static_assert` on the C++ side.
- The CPU keeps a mirror of the particles: the positions of the fixed ones are always where they are, the others where
  they were when they were last read back.

## The simulation and the effects

The objects made of particles (`Rope`, `Cloth`, `LooseParticles`) are simulated in the fixed steps of `FrameTime`, against
the planes of the `PlaneCollider`s and the solids of the `SphereCollider`s, `BoxCollider`s, `CapsuleCollider`s and
`MeshCollider`s. The particles are not entities, the objects are. Two systems do it, which differ by what they promise and
not by the hardware:

| | The simulation: `PhysicsSystem` | The effects: `PhysicsEffectsSystem` |
|---|---|---|
| Which objects | all, but the ones with a `PhysicsEffectTag` | the ones with a `PhysicsEffectTag` |
| Solver | `ParticleSolver`, on the CPU | `GpuParticleSolver`, on the GPU |
| Who knows where they are | the game, at once | who draws them; nothing is read back |
| What they touch | the colliders and each other | the colliders and the other effects: they push nothing of the simulation |
| For | what matters to the game, precisely | many particles that are only seen: debris, a heap of sand, cloths |
| Without a GPU, as on a server | works | is not there, and neither are its objects |
| Where the particles are | `ParticleBody`, `PhysicsState` | `EffectBody`, `PhysicsEffectsState` |

**One direction.** The simulation publishes the colliders (`PhysicsColliders`: where they begin, and where they go in the next
steps, relative to the origin), and the effects read them. Nothing goes the other way: `PhysicsSystem` does not know that there
are effects (tested, `ArchitectureTests`), so an application without them does not make the second system, and what the effects
need costs the simulation nothing (each has its own substeps). A tagged object in an application without the effects is not
simulated: it does not move to the CPU, where it could be too much.

**Why not one system with a flag.** It was so until 2026-12-22: a description asked for the GPU (`IsOnGpu`), and one system kept both
solvers, with two branches at every step of its work. The flag said where an object is computed, but what changed for the game was
what it could do with it. Decided with the user. Not done on purpose: one interface over the two solvers, which would promise what
the GPU cannot give; a switch to the GPU by itself above some quantity, which would change how an object behaves; the same features in
both. What is new and concerns the game (rigid bodies, joints) goes in the simulation only.

**What they share** is what is the same for both, in `Core/Physics/`, and does not know which solver it works for:

| Part | What it does |
|---|---|
| `ParticleShapes` | the particles and the constraints that a description asks for |
| `SceneColliders` | the colliders of the scene, for the simulation, which publishes them |
| `ParticleObjects` | how the objects follow their entities: the anchors, what is carried, the substeps they need |
| `DescriptionChanges` | the entities whose description, or tag, changed |
| `StaleBodies` | the bodies that a solver has to let go: of what is gone, and of what changed, which is made again |
| `SolverUtils` | the few calls that give all this to a solver: templates on the concept `SolvesParticles`, as nothing is chosen while running |

Both run before `TransformSystem`, the effects after the simulation, so they read where the entities are with
`TransformUtils::ComputeWorldTransform()`.

### Lifetime of an object

An object is made from its description once. When the description is replaced (`PhysicsFactory`, `registry.replace()` or
`patch()`, not by writing into the component, which nothing sees), it is made again from the new one, as the first time:
where its entity is, at rest. So it is when a `PhysicsEffectTag` is added or removed, in the other system. When the description is
removed, its particles go. When a `ParticleBody` or an `EffectBody` goes, it is collected (a registry binding, bookkeeping only, see
`RegistryBindings`) and its places are freed in the next update.

The places of the particles that went stay in the arrays of the solver, free, until another object takes them: the arrays do
not shrink, and the particles that are left are not moved. A step of the `ParticleSolver` does not walk the free places after
the last particle (`_integrate` and `_updateVelocities` stop at `RangeAllocator::GetUsedEnd()`). It did, and also the places
that the arrays get when they double. Measured on 2026-12-21 with those two loops alone, 10 substeps, GCC 15: 100,000 free
places cost 38 ms a step compiled as the debug build is (`-g`, not optimized) and 1 ms with `-O3`. So an editor built in Debug
stayed slow after 100,000 loose particles were deleted: reported by the user, who then added a rope and saw the same lag. A free
place before a particle that exists is still walked. The `GpuParticleSolver` works on its free places too: not measured.

### Anchors

The fixed particles of an object (the end of a rope, the pins of a cloth) are its anchors: they follow its entity. Their
place in the space of the entity, without its scale, is written when the object is made, so that changing its
description afterwards moves nothing. Before each step the anchors go where their entities are, during it (`ParticleObjects`).

But not into a collider, for an object that collides: its anchors are fixed particles, which nothing stops, while the
rest of it is stopped, and what links them would pull it through the collider, all of it to one place (measured: a cloth
whose entity went a meter under the floor and back went through itself 237 times, and stayed knotted). They stop where the
nearest of them is out of it, all moved by the same, as if their entity was there (`FindWayOut()` of `ColliderSet`). So the anchors of an
entity that is in a collider are not where it is, until it comes out.
Since then that cloth goes through itself 4 times, none that can be seen. The anchors of an object that does not collide (radius 0)
go anywhere. No engine that was read does this: Unreal, Vellum and Obi have hard pins that the user keeps out of the colliders, or soft
ones (a constraint to the target with a compliance, so that the collider wins), and raw NvCloth lets the colliders move the fixed
particles. Soft pins are the known alternative if this one shows its limits.

### Held objects carried as a whole

An object that is kept out of itself (`SelfDistance`) and has anchors: its particles go no faster than
`VE::Particle::SelfTravelShare` allows, so they cannot follow anchors that go faster. Pulled by them all the same, the
object goes through itself, and stays knotted. So what its entity did since the last step beyond what its particles can
follow carries the object as a whole (`CarryParticles`), and its anchors are left with the rest. An entity that jumps
(moved while the simulation is paused, or all at once) takes its object with it, as it is; one that is dragged fast
leaves it the pull of a slower drag. As the cloths of the engines do, with a different measure: NvCloth and Unreal let the
cloth feel a share of the motion of its frame (inertia scale, velocity scale) and none of what is beyond a threshold
(teleport); here the limit is what the particles are allowed to do.

### Substeps

A step is divided into the substeps of `PhysicsSettings`, or into more when a collider goes further in it than the
particles of an object that is kept out of itself may, which go no further than `VE::Particle::SelfTravelShare` of their
`SelfDistance` in a substep (`ParticleObjects::FindSubsteps`). Such a collider pushes them further than that, through the rest of their
object, which stays knotted on it (measured: see `ClothThroughItselfPushed` in `GpuPhysicsSystemTests`). With enough
substeps that it goes no further than they may in each, they get out of its way; up to `PhysicsSettings::MaxSubsteps`,
beyond which it is faster than what is paid for. The simulation and the effects count them apart, each for its own objects.

Only the colliders that come near the object count (`ColliderTravel`), where it may be: within what it is long of its entity, for the ones
with anchors. The others may be anywhere: every collider counts. How far the collider goes counts, not how far from the
object: a collider that moves with the entity of an object that is carried counts as much as one that comes at it.
A cape and the capsules of who wears it, or a fast vehicle with a flag, pay for substeps they do not need. Not done.

It is the rule of the speed limit turned around, and ours: nothing was read that does it. Measured on a box moved around by hand in a
hanging cloth (six walks, how many times the cloth goes through itself on the GPU and on the CPU): at 26 m/s 24 and 22 before, 6 and 9
since; at 52 m/s, which would take 44 substeps, 256 and 218 before, 30 and 45 since. Not none: a held cloth that a collider pushes
further than it reaches cannot be where both want it. Asking for 2 to 4 times those substeps changed nothing that could be measured.

### Drawing

What is drawn is between where the particles were before the last step and where they are (`FrameTime::FixedStepAlpha`),
so that the motion is smooth when the frames and the steps do not line up. `PhysicsSystem` keeps the previous positions of its
solver; the GPU solver keeps its own.

The physics draws nothing, and who draws does not know the solvers. At every update `PhysicsSystem` writes from scratch `ClothShapes`, where the
particles of each cloth are, and `PhysicsEffectsSystem` writes `PhysicsEffectsState`, the buffers where all of its particles are (the `EffectBody`
says which ones are of a cloth). `ClothMeshSystem` moves the vertices of the meshes there: on the CPU for the first, and for the effects with
`ClothVertexWriter`, which writes the positions and normals of all of them in one dispatch straight into the buffers of `MeshStore`.
A cloth on an entity that already has meshes is not drawn.

The box of a cloth written on the GPU is the only thing that comes back, and nothing waits for it: the same dispatch finds it, a
`GpuReadRequest` gives it some frames later. It is late, so the mesh and the entity get it enlarged by how much it changed since the one read
before, as if the cloth went on that way. A test draws a cloth that falls into the view from above it: with the box left where the
mesh was made, it is culled and never seen.

### Meshes

The triangles of a mesh that a `MeshCollider` uses are read from the store and put in a `TriangleBvh` the first time,
which waits for the GPU, and kept by `SceneColliders` at an address that does not change, which the solvers keep. Never removed: a mesh that
is gone leaves its tree.

### How the objects are made

- **Rope**: a line of particles, straight along the X axis of the entity; the first hangs from the entity, the mass is
  shared by the others. When it stays out of itself, the end of a rope that whips is slower than it would be. Its segments overlap
  where they meet, so its particles do not collide with each other as spheres of its thickness: when it stays out of
  itself, they are kept as far from each other as a segment is long.
- **Cloth**: a grid of particles, flat in the XZ plane of the entity, an edge along X centered on it, row after row from
  there towards Z. The mass is shared by all the particles:
  what the fixed ones weigh is held by their pins. Three kinds of distance constraints: the sides of the squares (the
  threads, which do not stretch); their two diagonals (without them a square becomes a rhombus for free, and the cloth a
  net); the second next particle (bending: it gets closer when the cloth folds at the one in between). When it stays out
  of itself, its particles are kept as far from each other as its squares are large.
  With the default sizes, a fold of 90 degrees shortens the bending distance by 6 cm and a particle weighs 0.01 N: with a
  bending compliance of 1 m/N, it folds under its own weight. Staying out of itself costs more: all its particles look
  around them in every substep. Its particles then go no faster than a fifth of the shorter side of its squares in a
  substep (12 m/s with squares of 10 cm and 10 substeps: it falls no faster).
- **LooseParticles**: a block of particles, a little apart so that they do not start in contact.

The colliders are as large as their entities (a collider is the shape of what is seen there), while the sizes of the
objects made of particles are in meters, without the scale of the entity. A `MeshCollider` makes a solid for each mesh
of its node.

### What is tested

Every property against the physics it stands for: free fall, the length of a rod, the period of a spring (2π √(m × compliance)), the
extension of a hanging one (m g × compliance) whatever the substeps and the step, the momentum, the height of a bounce (restitution
squared), a slope that holds when the friction is more than its tangent, a slide that stops after v² / (2 × friction × g), and that a
falling pile never gains energy.

The effects are compared with the same scene simulated without the tag, only where the two solvers must agree (`GpuPhysicsSystemTests`). The parts
that they share are tested alone, without a GPU (`ParticleShapesTests`, `ColliderSetTests`).

## Colliders

### Kinematic colliders (KinematicColliders)

Colliders that the game moves and the physics feels: kinematic, as the physics engines call them. One that is moved goes
to its new place during the next step, a part in each substep, so the particles it meets get its motion instead of being
taken out of it as from one that jumps there. `KinematicColliders<T>` only knows where they are, for both solvers: it
pushes nothing.

A template, not an interface: the colliders of a kind are in an array of their own, and nothing is chosen for each of
them. What a kind does when it is moved is a specialization of `VE::Kinematic::Traits<T>`, next to the kind
(`MovingPlanes.h`, `MovingSolids.h`), as `std::hash`; the concept `KinematicShape` checks it. A collider that is still
stays exactly where it was put: start and target are assigned, not computed, and compared exactly.

### Planes

The particles stay on the side the normal points to: dot(Normal, position) + Distance >= radius. A plane that is moved
throws what it meets, as a floor that rises under it; it does not carry what lies on it, as only how fast its surface goes
along its normal is known.

### MeshCollider

The meshes of a mesh node as surfaces the particles cannot go through: scenery, a floor that is not flat, a wall. It
follows its entity, with its scale. The triangles are read when the collider is first seen: a mesh whose vertices move
afterwards, as the one of a cloth, is not followed. For something that moves, a few spheres, boxes and capsules cost much
less: every particle near a mesh looks for its nearest triangle in every substep.

Measured on 20,000 triangles against a flat floor, on the GPU: a cloth 1.7 ms a step for 0.6, 64,000 spheres 5.0 for 1.8, and 1000 spheres 2.4 for
0.8, which is not understood. A particle of 2 cm at 60 m/s is taken back (tested); one that is put on the other side stays there.

Chosen for a game, where the scenery is triangles and what moves is spheres, boxes and capsules. A field of distances (SDF) in a 3D
texture, which Flex, Obi, Vellum and PhysX offer for a few complex props and which makes them solid, was read about and not done.

### Solids

A sphere, a box, a capsule (a cylinder along its Y axis with a half sphere at each end), or the surface of a mesh.

A solid carries what lies on it as much as the friction holds: a box that goes sideways at 1 m/s has it 10 cm behind, with a friction of 0.5.

To add a kind: a struct with only its sizes in the variant `SolidShape` (its place there is the number the shaders know it by), its
distance and its reach in `Solid.cpp`, the same distance in `ParticleColliders.glsl`, its sizes in `GpuColliders::_packSizes`, its
`ScaleShape` in `SceneColliders.cpp` and its `DrawShape` in `PhysicsDraw.cpp`, a component, a function of `PhysicsFactory` and a view in `SceneColliders::_gatherSolids`. Nothing
else knows the kinds, and a visit that misses one does not compile.

A mesh is a surface without an inside: what tells its two sides is where the point comes from. The surface is the plane
through the point of the mesh that was the nearest to where the point was before its motion, facing it: a point that went
through a triangle is behind that plane, and is taken back to the side it came from. Contact planes found where the motion
begins, as in NVIDIA Flex and in Lewin, "Cloth Self Collision with Predictive Contacts", GDC 2018.

### TriangleBvh

The triangles of a mesh in a tree of boxes (a bounding volume hierarchy), to find the point of its surface nearest to a
point without looking at all of them. Each node has the box of its triangles, and either two children or a few triangles;
a search goes into the nearer child first, and skips the boxes further than the nearest point found so far. As the meshes
of NVIDIA Warp (`warp/native/bvh.cpp`, `mesh.h`): split at the median of the longest side of the box, searched with a
stack. The nearest point of a triangle is found as in C. Ericson, "Real-Time Collision Detection", 5.1.5. Made once, from
a mesh that does not change shape: who moves the mesh as a whole moves the points into its space instead. The nodes and
the vertices are kept as `ParticleColliders.glsl` reads them, which does the same search.

## SpatialHash

Space is divided into cubic cells, and each cell is hashed into a table, so that the grid has no bounds and costs memory
only for the points. Built from scratch with a counting sort: count the points of each slot, add the counts up into where
each slot begins, then put each point in its place. Everything is a flat array, as on the GPU. Two cells may share a slot:
a query then also sees the points of the other cell, which the caller tells apart by their distance.

A distance not larger than a cell covers 3 cells along each axis, 4 when the rounding of the two ends puts them one cell
further apart: about 2 queries in 100000 for each axis, with a distance of exactly a cell of 0.2, which is what a particle
of the largest radius asks.
