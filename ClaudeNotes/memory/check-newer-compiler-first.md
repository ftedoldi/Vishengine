---
name: check-newer-compiler-first
description: "before ruling out a C++ feature as \"not in our compiler\", check whether a newer compiler release supports it"
metadata:
  node_type: memory
  type: feedback
  originSessionId: 40b5c5bd-865c-49c6-88b6-8b3240401d0f
  modified: 2026-12-16T19:59:16.817Z
---

Before ruling out a C++26 feature because the compiler of the project lacks it, check whether a newer release has it
(GCC release notes, MinGW builds), and propose the upgrade if it does.

**Why:** on 2026-12-16 I proposed a hand-written registration builder and ruled out C++26 static reflection because GCC 15.2
lacks it; GCC 16.1 (April 2026) already had P2996 + P3394 annotations behind -freflection, and 16.2 MinGW builds existed.
The user: "stai veramente scartando la reflection statica di c++26 solo perché non abbiamo il compilatore aggiornato?"

**How to apply:** the "Not in our compiler yet" table of the cpp-modern-ecs skill is a snapshot of one compiler, not a fact
about the language: re-check it against the latest releases whenever a feature from it would change a design. See
[[load-cpp-skill-before-writing]] and [[read-the-literature-before-inventing]].
