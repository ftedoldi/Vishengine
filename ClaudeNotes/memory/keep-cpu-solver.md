---
name: keep-cpu-solver
description: "Both particle solvers are used, like PhysX/Havok/Jolt: CPU by default for gameplay, GPU per object for effects"
metadata:
  node_type: memory
  type: project
  originSessionId: d0ab118f-c927-42ac-bac3-c46ac58ec9e5
  modified: 2026-12-05T10:47:16.256Z
---

On 2026-12-05 the user decided to work as the most used physics engines: most of a game simulated on the CPU (`ParticleSolver`), and on the GPU (`GpuParticleSolver`) only what needs it: debris, smoke, fluids. Rigid bodies are planned after this.

**Why:** a normal game has few simulated objects and reads them every frame; the CPU is faster there (1000 spheres 1.4 ms vs 2.2 on GPU) and more exact (Gauss-Seidel, pairs along the path). The GPU is for scale (see [[engine-purpose]]).

**How to apply:** never remove the CPU solver or reduce it to a test oracle, and never send every object to the GPU. The choice is per object, `IsOnGpu` on `Rope`/`Cloth`/`LooseParticles` (default false), implemented on 2026-12-05. Objects in different solvers do not touch each other; colliders stop both. See [[physics-own-xpbd]].
