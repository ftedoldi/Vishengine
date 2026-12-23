---
name: commit-without-asking
description: "In Vishengine I may commit my work as I go, without asking first; never the user's own untracked files"
metadata:
  node_type: memory
  type: feedback
  originSessionId: a3831233-2de6-43c9-9730-4c4620642058
  modified: 2026-12-03T12:50:53.018Z
---

On 2026-12-03, on branch `xpbd-physics`, the user said: "Intanto crea commit non farti problemi" (while telling me to go on with the physics plan). Until then the rule was to commit only when asked.

**Why:** the working tree had piled up five steps of work, and the user did not want to be asked each time.

**How to apply:** commit finished, tested steps as I go, one commit per step, in the style of [[commit-message-style]] (short title only). My interpretation: this covers commits on the working branch, not pushing, merging or rewriting history, which I still ask about. Do not commit files I did not make (e.g. `Assets/Default/Venezia_Huge.glb`, 375 MB, untracked).

On 2026-12-15 the user added: "Per il commit crea un branch e non pushare direttamente su master". New work goes on a branch of its own (e.g. `reflection`), never committed on `master`; still no push.
