---
name: commit-message-style
description: "Vishengine commits are a short title only — no body, no Co-Authored-By or any other mention of Claude"
metadata:
  node_type: memory
  type: feedback
  originSessionId: b3046153-3e24-4fd5-9647-1e9221dd971b
  modified: 2026-12-02T17:07:19.042Z
---

Every commit in Vishengine is one short title line and nothing else: no description/body, no `Co-Authored-By: Claude ...` trailer, no "Generated with Claude Code" line, no other mention of Claude.

**Why:** on 2026-12-02 the user asked to rewrite the whole history where Claude was cited ("non più descrizione del commit, titolo del commit breve e togli il tuo co-author") and to make all later commits follow the same rule. The 93 cited commits were rewritten that day.

**How to apply:** `git commit -m "<title>"` with a single line, imperative English, 50 characters or less (the 50 is my reading of "breve": the user did not give a number). This overrides the default attribution trailer of Claude Code. The explanation of why a change was made goes in the reply to the user, not in the commit. Same for pull request descriptions: no attribution line.

When rewriting history here, limit the range to the commits that must change: older commits made on GitHub are signed, and `git filter-branch` over everything strips the signatures and changes their hashes for nothing.
