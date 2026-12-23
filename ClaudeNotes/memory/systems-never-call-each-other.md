---
name: systems-never-call-each-other
description: "Vishengine architecture rule (user calls violations serious): ECS systems must not call each other, not even through std::function, callbacks or pointers; they communicate via components"
metadata:
  node_type: memory
  type: feedback
  originSessionId: 7f59affa-e4a5-4577-84b5-9e731e5fbb97
  modified: 2026-12-01T11:24:46.376Z
---

In Vishengine the systems must be independent: a system never calls another one, neither directly nor in disguise (a
`std::function`/lambda injected in `Game`, a pointer to a system, a synchronous `dispatcher.trigger` used as a call).

**Why:** on 2026-12-01 I made `PickingSystem` take a `std::function` that called `RendererSystem::PickMesh`; the user called
it a hack, "grave", and asked to remember it. It hides the dependency, runs a system outside its turn in
`Game::_renderFrame`, and gives it duties that are not its own.

**How to apply:**
- Request/answer between systems: components in the registry (e.g. `PickRequest` -> `PickResult`, as already `RenderTarget`),
  each system working in its own `Update`, in the order of the frame.
- Notifications too are data, not dispatcher events: one-frame event entities or a resource in `registry.ctx()` (e.g.
  `TransformChanges`), cleared by a cleanup step. Since 2026-12-01 the user wants the `entt-ecs-architecture` skill followed.
- Injecting shared resources (`Octree*`, `ThreadPool*`, controllers) is fine; injecting a system is not.
- If a design seems to need a system-to-system call, stop and propose a data-driven one before writing it.
