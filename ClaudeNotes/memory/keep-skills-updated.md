---
name: keep-skills-updated
description: "Vishengine: the skills in claude-skills/ are in English, versioned in git, and must be updated whenever a discussion changes or adds a rule"
metadata:
  node_type: memory
  type: feedback
  originSessionId: b3046153-3e24-4fd5-9647-1e9221dd971b
  modified: 2026-12-02T14:44:04.026Z
---

Keep `claude-skills/` (entt-ecs-architecture, -review, -performance, and cpp-modern-ecs since 2026-12-02) up to date with what is decided in the discussions, in English.

`cpp-modern-ecs` is loaded by Claude Code through a junction, `~/.claude/skills/cpp-modern-ecs` -> the folder in the repo: edit the repo file only, never make a copy. The user wants the project on the newest C++ standard (C++26 since 2026-12-02, GCC 15.2 MinGW): when the compiler is updated, check again the "not in our compiler yet" table of that skill.

**Why:** on 2026-12-01 the user asked to rewrite them in English, push them, and "from now on we always keep it updated based on what we
discuss", after the old text had been pushing me to overuse ECS ([[dont-overuse-ecs]]).

**How to apply:** when the user decides or corrects an architectural rule, edit the skill in the same piece of work and say what changed.
Being asked once to push the skills is not a standing permission to push: commit/push still only when asked.
