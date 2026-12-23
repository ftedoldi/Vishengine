---
name: short-comments-docs-for-reasons
description: "headers documented in Doxygen style with the contract only (what, params, return), never how; reasons, measurements and papers go in Docs/<Subject>.md"
metadata:
  node_type: memory
  type: feedback
  originSessionId: d0ab118f-c927-42ac-bac3-c46ac58ec9e5
  modified: 2026-12-14T16:42:44.472Z
---

Long explanations, measured numbers, alternatives tried and references to papers go in `Docs/<Subject>.md` (physics: `Docs/Physics.md`), and the code says "See Docs/Physics.md."

Since 2026-12-14 functions, classes and namespaces in headers are documented in Doxygen style (`/** @brief ... @tparam ... @param ... @return ... */`) with the contract only: what it does, its parameters, what it returns, preconditions. Never how it works inside. Comments inside function bodies are rare: a one-line reason the code cannot show.

**Why:** on 2026-12-05 the user found ParticleSolver.h with ~50 lines of comment ("troppa documentazione a caso"). On 2026-12-14 they called my comments in Core/Reflection.h and Editor/ReflectedInspector.h "veramente disgustosa": "Devi scrivere cosa fa la funzione ma senza dettagli implementativi. Usa pure lo stile doxygen da ora in avanti".

**How to apply:** new and touched code gets Doxygen docs; older `//` comments are not converted unprompted ([[fix-what-was-named]]). The rule is also in the cpp-modern-ecs skill, Comments ([[keep-skills-updated]]). References go in the doc: [[read-the-literature-before-inventing]].
