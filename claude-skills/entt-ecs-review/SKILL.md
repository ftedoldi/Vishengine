---
name: entt-ecs-review
description: Use it to review existing EnTT code, or a diff, in Vishengine. It finds abuses of ECS, dependencies between systems, lifecycle and iteration bugs, duplicated data, removed APIs and performance problems, with concrete fixes.
---

# Reviewing EnTT code

Apply the rules of `entt-ecs-architecture` and `entt-ecs-performance`. Version in the project: EnTT 4.0 (`Libs/entt/src/entt/config/version.h`).

## Procedure

1. Map the structure: `Components/`, `Resources/`, `Systems/`, `Editor/`, `AssetStores/`, the pipelines (`Core/Engine`, `Core/RenderPipeline`, `Editor/EditorApplication`), the signals (`Core/RegistryBindings.h`).
2. Run `ArchitectureTests` and `SystemContractTests`: they cover includes, dispatcher, static state and contracts. Do not redo by hand what they check.
3. Run the searches below for the rest.
4. Read every system involved and go through the checklist, **starting from the abuses**.
5. Verify every finding in the code: no false positives from grep. Say whether you reproduced it or only read it.
6. Report in the format at the end.

## Quick searches

```bash
# sign of abuse: destroy the previous one, create the new one
grep -rnE -A4 'registry\.destroy\(.*begin\(\)' Systems Editor --include=*.cpp
# the component types: few uses = probably not a component
grep -rnoE 'struct \w+' Components Editor/Components --include=*.h
# writers of a derived component: there must be one
grep -rnE 'writes:.*\bWorldTransform\b' Systems Editor/Systems --include=*.h
# events that may overwrite each other
grep -rnE 'emplace_or_replace<\w*Event' Systems Core Editor --include=*.cpp
# pointers to resources taken before an emplace in the context
grep -rnE 'ctx\(\)\.(find|get|emplace)' Systems Editor --include=*.cpp
# removed or slow APIs
grep -rnE 'entt::observer|runtime_view' --include=*.cpp --include=*.h . --exclude-dir=Libs
```

## Checklist

### Abuse of ECS (always report)
- A component or an entity for something unique: it should be a resource.
- Entities used as a queue: it should be a list in a resource.
- A system of one line, or one that only exists to empty the queue of another.
- A component with one writer and one reader, on a single entity; or used by one system only.
- A resource used by one system only: it should be a private member.
- A request/answer entity with a single asker: it should be a resource.
- A derived value that its other users compute again by themselves; an event that nobody listens to.
- Debug features, caches or GPU objects modeled as components.
- Many new types for little logic: propose the simplest version, and count the types that go away.

Ask the opposite too: a simplification that makes a system call another one is not acceptable. Do not report either a small system that works on any number of entities at a precise moment of the frame and introduces no types (`DestroyDeadSystem`, `FramebufferSystem`): as a function it would be the same code somewhere else.

### Architecture (blocking)
- A system calls, includes or knows another system, also through callbacks.
- Order decided outside of the pipeline.
- `static`/global state, or what a system leaves in `GpuCommands` (pipeline, bindings, render target), as a channel between systems.
- Real work inside GLFW, dispatcher or signal callbacks.
- Components with logic, pointers to the registry, `shared_ptr` to assets.
- The same data in two places; a derived value with several writers, or written by the UI too.
- The engine knows the editor; a panel knows a system.
- A change that requires remembering a flag or a signal, without a single place for it.

### Correctness (blocking)
- During an iteration: destroying other entities, or adding/removing the iterated types on others.
- A stored `entt::entity` used without `valid()`/`contains()`.
- `get<T>` of a component that is not guaranteed; `emplace` of one that is already there.
- Lists that are never emptied (also when their consumer returns early), or emptied before everybody has read them.
- `on_update` expected, but the change is made through a reference.
- Orphan children; assets that are never released.
- Storages created in parallel.

### Performance (to be measured, see the skill)
- Missing `const`; `get` for types that are already in the view.
- Signals or reactive storages on hot components.
- Hot components with `std::string` or containers.
- Scattered access in hot loops.

## Format of the report

For each problem, the most serious first:

```
[abuse|blocking|correctness|performance|nit] path/file.cpp:line
Problem: what happens, and in which concrete scenario. Reproduced or read.
Fix: the proposed change, with a snippet if short. For abuses: which types go away.
```

End with the number of problems for each category, and the missing tests. If a rule of the skill is not worth it in the specific case, say so instead of applying it.
