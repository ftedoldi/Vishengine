---
name: no-big-lambdas
description: never put a large or recursive lambda inside a function; a longer step is a named function in the unnamed namespace
metadata:
  node_type: memory
  type: feedback
  originSessionId: d0ab118f-c927-42ac-bac3-c46ac58ec9e5
  modified: 2026-12-05T13:51:04.191Z
---

Lambdas stay a few lines long, read where they are written. A longer step, or a recursive one (`this auto& self`), becomes a named function in the unnamed namespace of the `.cpp` (a private member only if it needs the members).

**Why:** on 2026-12-05 the user found the recursive `build` lambda inside the TriangleBvh constructor hard to read; as a free function `BuildNodes` it was "molto più chiaro". They asked me not to make functions long with big lambdas again.

**How to apply:** when writing or refactoring C++ in Vishengine, check lambdas before finishing. The rule is in claude-skills/cpp-modern-ecs ([[keep-skills-updated]]); see also [[short-comments-docs-for-reasons]].
