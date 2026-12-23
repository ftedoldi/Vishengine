---
name: dont-overuse-ecs
description: "Vishengine: the user finds that I overuse ECS; use entities/components/systems only for things with an identity, otherwise a plain resource, class or function"
metadata:
  type: feedback
---

Do not turn everything into entities, components and systems. Pick the simplest thing that keeps the systems independent
([[systems-never-call-each-other]]).

**Why:** on 2026-12-01, while reviewing the picking code (SelectionPick, PickingRay, PickingRaySystem, PickingRayLine for one debug
line), the user said I am "abusing the ECS architecture to do anything" and asked for more focus on this. They liked the
Unreal-like debug lines (`DebugLines` resource: `Add(start, end, color, duration)`, no entity and no new system).

**How to apply:**
- Entity/component: only if it has an identity (somebody looks it up, changes it, links to it) or there are many of them in the scene.
- At most one of it: a resource in `registry.ctx()`. "Destroy the previous one, create the new one" is the smell.
- Produced and consumed (draw orders, one-frame queues): a list in a resource, emptied by its consumer.
- Debug helpers, caches, GPU objects: plain classes/resources. Ask whether a new system is needed before writing it.
- The entt-ecs skills are a guide, not a reason to add ceremony: say so when a rule costs more than it gives.

The up-to-date skills are in the repo (`claude-skills/`, rewritten on 2026-12-01 with the user's permission to edit them as needed);
the copies under `~/.claude/skills/synced` are older and more generic: when they disagree, follow the repo ones.
