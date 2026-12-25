---
name: entt-ecs-review
description: How to review code in Vishengine. Load it to review existing code or a diff - abuses of ECS, dependencies between systems, lifecycle and iteration bugs, duplicated data, performance - and for the format of the report.
---

# Reviewing in Vishengine

The rules are in the other skills: architecture, performance, C++, and GPU for what draws or computes there. This one says how to look, what counts most, and how to report. It names nothing of our code on purpose.

## Procedure

1. Map the parts involved: data, systems, the pipelines that order them, the signals.
2. The tests on the sources already cover who may include whom, events, static state, contracts, comments and names: do not redo their work by hand. **Run tests or a build only if the user asked for it**; otherwise read, and say that nothing was run.
3. Search for the signs below, then read every system involved, starting from the abuses.
4. Verify every finding in the code. Say whether it was reproduced or only read.
5. Report. Fix only what was asked: a flaw gets the smallest fix, a redesign is proposed.

## What to look for

**Abuse of ECS** (always report)
- An entity or a component for something unique; entities used as a queue; a request entity with a single asker.
- A resource that one system uses: it is a private member.
- A system of one line, or that only empties the queue of another.
- A derived value that others compute again; an event that nobody listens to.
- Many new types for little logic: propose the simplest version, and count the types that go away.
- Not an abuse: a small system that works on any number of entities at a precise moment and adds no types. And a simplification that makes one system call another is not acceptable.

**Architecture** (blocking)
- A system that knows another, also through a callback. Order decided outside the pipeline.
- State shared through statics, or through what a pass left in the GPU recorder.
- Real work inside a callback of the window, of the dispatcher or of a signal.
- Components with logic, or that point to the registry or to an asset.
- The same data in two places; a derived value with two writers, the interface included.
- The engine that knows the editor; a panel that knows a system.
- A change that requires remembering a flag, without one place that does it.

**Correctness** (blocking)
- While iterating: destroying other entities, or adding and removing the iterated types on others.
- A stored entity used without validating it. A component taken as guaranteed that is not, or added twice.
- A list that is never emptied, also when its consumer returns early, or emptied before everybody read it.
- A signal expected after a change made through a reference.
- Children left without a parent; assets never released; pointers to resources taken before another is added.
- Storages created inside a parallel loop.

**Performance** (say it is to be measured)
- Structural changes, signals or reactive storages on hot components; scattered access or containers in hot loops; allocations at every frame.

## Format of the report

For each problem, the most serious first:

```
[abuse|blocking|correctness|ownership|types|interface|performance|nit] path:line
Problem: what happens, in which concrete scenario. Reproduced or read.
Fix: the proposed change, short. For an abuse: which types go away.
```

End with how many there are of each kind, and the missing tests. If a rule is not worth it in the case, say so instead of applying it.

## Large works: a plan before, a reviewer after

A large work is one of several commits, or one that adds a part to the engine. A small one needs neither.

- **First of all, a survey**: every technique of the area that the engine may ever have, not only the next one, from the literature and from the code. For each, what it needs that is not there, what it gives to others, what it would change. What two or more of them need is a foundation: it comes first, on its own, and is designed for all of who will use it. The order comes from the needs. A temporary value in a plan, "until the other part comes", is the sign of a wrong order. What was left for when a measurement asks is looked at again: the measurement may have arrived. The reason: the ambient occlusion was begun before the occlusion culling and the ambient light that it stands on, and each feature would have become a refactor of the one before.
- **Before**: a short plan with the questions for the user, what was decided, what is left out on purpose, and a list of what must be true at the end, each thing with how it is checked. No code until the user approves it. The list is written first because, written after, it says what was done and not what was needed.
- **After**: one reviewer that only reads, that did not see the work being done, and is given the plan and the diff but not the opinion of who wrote it. Who wrote the code tests only where they already doubted. Once, at the end: a review costs too much for every commit.
- **It leaves style out.** Who is asked to find problems always finds some, and correcting them all leaves layers and tests for cases that cannot happen.
- **A finding is a place to look, not a mistake.** Verify it in the code, and when it can be, with a test that fails, before correcting it. Say which ones were rejected, and why.
