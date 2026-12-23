---
name: common-setup-stays-in-engine
description: "what every application needs (e.g. the main framebuffer) stays in Engine, not duplicated in Game and EditorApplication"
metadata:
  node_type: memory
  type: feedback
  originSessionId: 4cabaa79-432e-4de2-bdd0-71c087a42c7c
  modified: 2026-12-02T09:20:54.675Z
---

What every application needs (e.g. the main framebuffer where its view is drawn) stays in Engine. Do not move it out so that Game and EditorApplication each create it themselves.

**Why:** I moved `_mainFramebuffer` out of Engine so that "Engine doesn't know which view is the main one". The user called the result a smell: two classes doing the same setup. It was reverted (2026-12-02).

**How to apply:** before removing a member from Engine, check whether every application would have to recreate it. If so, it belongs in Engine. A member that only carries a value from one init function to another (like the old `_shadowMap`) can still become a local variable.
