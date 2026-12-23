---
name: everything-as-lessons
description: "since 2026-12-14 work was taught as lessons; since 2026-12-16 lessons only for what really changes the architecture, the rest done and summarized"
metadata:
  node_type: memory
  type: feedback
  originSessionId: 40b5c5bd-865c-49c6-88b6-8b3240401d0f
  modified: 2026-12-16T18:00:00.000Z
---

On 2026-12-14, starting reflection and serialization, the user said: "L'implementazione, come per tutto, deve essere fatta sotto forma di lezioni". It extends to all work what [[vulkan-migration-to-learn]] already said for Vulkan. The same day, offered to write `DrawField` as an exercise, they answered: "fai pure tu. A me basta leggere quello che fai e capire per imparare. Ormai scrivere codice a mano ha perso senso a mio parere".

**Why:** the user wants to understand what the engine does, not to type it.

**How to apply:** I write all the code; no exercises to write, no "now you write X". For each step: start from the engine's current code, explain the concept plainly with a small concrete example (the user asked for practical examples when a lesson was too abstract), name the sources, show the design choices with a recommendation, then write the code and explain it piece by piece, including my own mistakes when they teach something. One concept at a time: a dense lesson was "non mi è chiaro molto". Reasons go in `Docs/<Subject>.md`. Still follow [[read-the-literature-before-inventing]], [[no-build-or-tests-unless-asked]], [[fix-what-was-named]].

**Narrowed on 2026-12-16**, after reflection lesson 2.10, asked whether 2.11 should be the colliders: "fai la consigliata. Ma finisci qua le lezioni a meno di qualcosa che architetturalmente cambia davvero". From then on a lesson only for a change of architecture (serialization, a new subsystem, a new rule of how the engine is organized). Mechanical work, such as registering more components with what already exists, is done and reported in a short summary: what changed, what the user will see, the tests, anything found on the way.
