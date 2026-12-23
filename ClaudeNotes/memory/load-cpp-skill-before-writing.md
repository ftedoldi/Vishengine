---
name: load-cpp-skill-before-writing
description: "before writing any C++ in Vishengine, load the cpp-modern-ecs skill and check the code against it; I forgot it once and broke four rules"
metadata:
  node_type: memory
  type: feedback
  originSessionId: 40b5c5bd-865c-49c6-88b6-8b3240401d0f
  modified: 2026-12-14T16:46:23.616Z
---

On 2026-12-14 I wrote `Core/Reflection.h` and the generic inspector without loading the `cpp-modern-ecs` skill. The user noticed: "ma mica ci siamo dati una regola sui namespace? Ma che ti sta succedendo? Hai dimenticato?". I had broken four rules: namespaces not `VE::` plus a short name, a function body in a header, a 16-byte handle (`entt::meta_data`) passed by `const&`, a `using namespace` at file scope in a test.

**Why:** the project's rules live in the skills, not in my head; without loading them I write generic C++.

**How to apply:** before the first line of C++ in a session, invoke the `cpp-modern-ecs` skill (and the ECS skills for systems and components), and go through its checklist before showing the code. See [[short-comments-docs-for-reasons]], [[keep-skills-updated]].

Since 2026-12-15 a PreToolUse hook in `.claude/settings.local.json` (local, ignored by git through the user's global ignore) reminds me of this before every Write or Edit on a `.h` or `.cpp` outside `Libs/`. A new PC needs it copied by hand. clang-tidy is in CLion (`C:/Program Files/JetBrains/CLion 2025.3.3/bin/clang/win/x64/bin/clang-tidy.exe`); new files need a compile database, which can be copied from `cmake-build-tidy` into the scratchpad with a neighbour's command. There is no clang-format on this PC.
