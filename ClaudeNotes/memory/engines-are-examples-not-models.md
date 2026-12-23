---
name: engines-are-examples-not-models
description: "When the user names an engine (Unreal...) as an example, don't cite it in code/docs as the model; reason from our engine and propose better ways"
metadata:
  node_type: memory
  type: feedback
  originSessionId: f1c9d303-451c-4a67-8b03-9db310098830
  modified: 2026-12-16T13:01:01.183Z
---

When the user says "do it like Unreal" it is an illustration of the goal, not the design to copy. Do not cite that engine in code, comments, docs or skills as the reason ("like the Developer modules of Unreal", "as DrawDebugHelpers"). Explain the design by what our engine needs (ECS, GPU-driven, scale), and say when a different way fits it better.

**Why:** 2026-12-16, after the debug separation was written up as "what Unreal does": "io ti ho detto unreal, ma non citarlo direttamente. Se ci sono modi migliori per il nostro engine possiamo parlarne".

**How to apply:** papers and known code read for algorithms are still cited, as [[read-the-literature-before-inventing]] says: that is where an algorithm comes from. An engine named as an example of how to organize things is not a source to quote.
