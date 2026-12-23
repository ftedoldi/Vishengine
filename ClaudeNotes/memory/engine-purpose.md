---
name: engine-purpose
description: Vishengine is meant for simple games or simple physics simulations with a huge number of entities
metadata:
  node_type: memory
  type: project
  originSessionId: e6854269-ae0a-4d7b-baed-76151b35f4e2
  modified: 2026-12-10T17:27:14.920Z
---

The user said (2026-12-01): the idea of the engine is to make simple games, or simple physics simulations, with a huge number of entities ("tantissime entity").

**Why:** scale matters more than variety of features: many simple things rather than few complex ones.

Update (2026-12-10): the user wants to sell a game made with it. Cloth and particles are a pillar of that game, not all of it: rigid bodies and many other features are planned.

**How to apply:** in design choices prefer what scales with the count (contiguous data, parallel, GPU-driven) and measure at scale; simplicity of features is fine. It drives the order of the physics work, see [[physics-own-xpbd]], and is not a reason to make particles entities, see [[dont-overuse-ecs]].
