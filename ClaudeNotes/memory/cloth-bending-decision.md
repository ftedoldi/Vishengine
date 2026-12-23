---
name: cloth-bending-decision
description: cloth keeps distance-only constraints (skip-one bending); isometric bending is the upgrade if the game ever needs more accuracy
metadata:
  node_type: memory
  type: project
  originSessionId: 40b5c5bd-865c-49c6-88b6-8b3240401d0f
  modified: 2026-12-14T14:26:55.355Z
---

On 2026-12-14 the user decided to keep the cloth as it is: distance constraints only (sides, both diagonals, skip-one for bending), which is the same model as the XPBD paper §6.4 (its "24k distance constraints" match our 64x64 grid). "Poi si vedrà più avanti" if the game with simulations needs something more accurate.

**Why:** the candidate upgrade, isometric bending (Bergou et al. 2006; in PBD Bender et al. 2014, survey 2017 §5.3), dominates the dihedral angle (7-11x cheaper bending forces per Bergou) but not our skip-one: my estimate was greedy colors 12 -> 22, about 1.7-1.8x the constraint pass, against bending independent of the resolution and in every direction. FEM triangles and Strain Based Dynamics only matter for really elastic materials; tethers (Kim 2012) only if a measurement shows pinned cloth stretching.

**How to apply:** do not propose changing the cloth constraints unprompted. If the user asks again, first measure the share of the step taken by constraints against collisions with ParticleSolverBenchmark, then consider isometric bending. See [[read-the-literature-before-inventing]], [[engine-purpose]].
