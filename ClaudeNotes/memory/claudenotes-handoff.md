---
name: claudenotes-handoff
description: "ClaudeNotes/ and a root CLAUDE.md carry my memory to the other computer; pushed on reflection since 2026-12-23, to be removed before merging"
metadata:
  node_type: memory
  type: project
  originSessionId: e6854269-ae0a-4d7b-baed-76151b35f4e2
  modified: 2026-12-10T22:22:05.406Z
---

On 2026-12-10 the user, moving to another computer with another Claude subscription, asked for everything we discussed to be available there, without pushing. I made `ClaudeNotes/` in the repo (listed in `.git/info/exclude`): a `CLAUDE.md` to put at the repo root there, copies of these memory notes, `EngineAndGame.md`, `GameDesign-OpereImpossibili.md`, `VulkanMigration.md` (written from [[vulkan-migration-to-learn]] only; its Details section is for the Vulkan session to fill) and `LEGGIMI.md` with the steps for the user.

**Why:** memory and transcripts are local; the repo is public, and the game is commercial, so nothing of it goes in git.

**How to apply:** keep `ClaudeNotes/memory/` and the root `CLAUDE.md` in step with my memory whenever a rule changes.

**Changed on 2026-12-23:** the user asked to push the branch and a context file so that a fresh session on the other PC has
everything: "pusha pure claude.md con la parte in più che poi verrà ripulita. Finito il lavoro verrà ripulito tutto da quello
che non serve". So the root `CLAUDE.md` and `ClaudeNotes/` (minus `GameDesign-OpereImpossibili.md`, which stays local: the
design is out of the public repo since 2026-12-14) are committed on `reflection`. Before merging into `master`, propose
removing them; the user knows git history keeps them. See [[engine-purpose]].
