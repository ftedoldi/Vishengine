---
name: fix-what-was-named
description: "When the user names a specific flaw (e.g. out parameters in public functions), change that, not the architecture around it"
metadata:
  node_type: memory
  type: feedback
  originSessionId: d0ab118f-c927-42ac-bac3-c46ac58ec9e5
  modified: 2026-12-05T14:58:46.031Z
---

When the user points at one flaw, fix that flaw with the smallest change that removes it, then offer anything larger as a proposal. On 2026-12-05 the user objected to `ContactSolver`'s public functions taking `ParticleArrays&`. I first merged the whole class into `ParticleSolver`, then made the functions take `&&` and return the arrays. The user corrected both times: an in-out parameter may be a `T&` (F.17; only a pure output must be returned, F.20), and a function that changes elements but never their count takes `std::span`s. The accepted fix was a struct of spans (`ContactParticles`).

**Why:** a restructure the user did not ask for undoes earlier agreed decisions (the split of the solver) and has to be reverted; and the user knows the Core Guidelines well, so check out vs in-out before calling something an "out parameter".

**How to apply:** read the complaint literally; if a bigger redesign seems better, say so in one line and ask before doing it. Related: [[short-comments-docs-for-reasons]], [[no-big-lambdas]].
