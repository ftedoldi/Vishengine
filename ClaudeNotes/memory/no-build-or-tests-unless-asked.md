---
name: no-build-or-tests-unless-asked
description: never build or run the tests unless the user explicitly asks for it; so do not commit unbuilt work either
metadata:
  node_type: memory
  type: feedback
  originSessionId: d0ab118f-c927-42ac-bac3-c46ac58ec9e5
  modified: 2026-12-04T21:04:38.451Z
---

Do not build (cmake --build) and do not run the test executables unless the user explicitly asks in that conversation.

**Why:** the user said so on 2026-12-04, while I was building and running the tests after a small refactor (moving Box::Empty into Box.h) that they had not asked me to verify that way.

**How to apply:** after an edit, stop at the change and say that it has not been built or tested; offer to build if it matters. The skill entt-ecs-architecture says "Commit only if the build and the tests actually pass", and [[commit-without-asking]] covers finished, tested steps: so work that was not built stays uncommitted, and I say so. On 2026-12-04 I broke this once (98091f1, SegmentDistance with exact zero tests, committed unbuilt) before noticing.

Exception since 2026-12-15: at the end of each lesson ([[everything-as-lessons]]) I may build (`cmake --build cmake-build-gcc16 --target Vishengine VishengineUnitTests`, with GCC 16.2 on the PATH: see the root CLAUDE.md) and run the unit tests without asking ("si puoi"), and commit on the lesson's branch if they pass. Outside the lessons the rule above still holds; the OpenGL tests are not included.
