---
name: read-the-literature-before-inventing
description: "before implementing something complex or solving an important problem in Vishengine, look in the literature for something to refer to, and say what comes from where"
metadata:
  node_type: memory
  type: feedback
  originSessionId: a3831233-2de6-43c9-9730-4c4620642058
  modified: 2026-12-04T10:00:44.667Z
---

The user's rule, 2026-12-04: "prima di implementare qualcosa di complesso o risolvere un problema importante cerca in letteratura se esiste qualcosa a cui puoi fare riferimento. Ha piu senso che inventare no?". It followed a first, softer question the same day ("Non so se e' meglio cercare e leggere dei paper per i problemi che hai trovato piuttosto che inventare"), after they tried the physics I had written and found it unstable, and after I admitted I had cited the literature from memory without reading it.

**Why:** reading found in an hour what my own heuristics had missed (the speed limit that keeps a cloth out of itself), and the parts I had invented and tuned on my own measures (relaxation of the Jacobi contacts, limit on leaving overlaps, grid as lists) were the ones the user doubted. (That those parts caused what the user saw is my interpretation: the measured cause of the knots was the missing speed limit.)

**How to apply:** before designing anything complex here (physics, GPU algorithms, and by the wording any important problem), read the primary sources (paper, slides, docs, source code) through agents with web access, and build on them. In reports, say for each part whether it comes from a source that was read (with the URL), from memory, or from me. When no source covers a case, say so plainly rather than presenting an invention as known practice. Small, ordinary code does not need a search. Brief the agents not to call any ZURU tool ([[no-zuru-tools-in-this-repo]]). A PDF the fetch tool saves in the session folder may be read directly ([[stay-inside-the-repo]]). See [[physics-own-xpbd]].
