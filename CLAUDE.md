# Vishengine: context for Claude

Vishengine is the user's C++26 ECS engine (EnTT 4.0.0, OpenGL 4.6, GCC 16.2 MinGW on Windows). It is the base of a game the
user wants to sell, Opere Impossibili, which lives in a private repo with this engine as a submodule.

This file and `ClaudeNotes/` carry what earlier sessions decided, because Claude's memory stays on the computer it was
written on. They were pushed on the `reflection` branch on 2026-12-23 at the user's request, so that a session on another
computer starts with all of it. **The repo is public: when the work is finished, before merging into `master`, remove this
file and `ClaudeNotes/` from the repo (the user's decision: "finito il lavoro verrà ripulito tutto").** Until then, keep them
up to date: when a rule or a decision changes, change its note in `ClaudeNotes/memory/` and the summary here.

## First thing in a new session

- If your own memory folder has no notes for this project, copy the files of `ClaudeNotes/memory/` into it (the index is
  `MEMORY.md`). Each note is one rule or decision, with its Why and How to apply: read the notes of a topic before working on it.
- Copy `ClaudeNotes/settings/settings.local.json` to `.claude/settings.local.json` if it is not there: it is a hook that
  reminds you of the C++ skill before every edit of a `.h` or `.cpp`.
- Talk to the user in Italian. Code, docs, skills, notes and commit messages are in English.

## Where things are

- `ClaudeNotes/memory/`: the rules and decisions, one file each (index: `MEMORY.md`).
- `ClaudeNotes/EngineAndGame.md`: the game, and how it sits on the engine (what goes in the engine, what in the game).
- `ClaudeNotes/VulkanMigration.md`: the agreed port to Vulkan, after reflection and serialization, as a study path.
- `claude-skills/`: the coding rules. `cpp-modern-ecs/SKILL.md` before writing or reviewing any C++ (load it as a skill if
  it is installed, else read the file); `entt-ecs-architecture`, `-performance`, `-review` for ECS code. Keep them up to date
  when a discussion changes a rule.
- `Docs/<Subject>.md`: the reasons, measurements and papers behind the code. `Docs/Reflection.md` and
  `Docs/Serialization.md` for the current work; `Docs/Physics.md` for the solver.

## The rules, in short (the notes have the details)

How we work:
- The user learns by reading: I write all the code, no exercises. Since 2026-12-16 a lesson (concept, small concrete
  example, sources, choices with a recommendation, then the code explained) only for a real change of architecture;
  mechanical work is done and summarized (what changed, what the user will see, the tests, what was found on the way).
- Load `cpp-modern-ecs` before the first line of C++, and go through its checklist before showing code.
- Read the literature before inventing (physics, GPU, any important problem); say what comes from a source read, from
  memory, or from me.
- Before ruling out a C++ feature, check whether a newer compiler release has it.
- Fix what was named with the smallest fix; propose a redesign, don't do it.
- An engine the user names ("like Unreal") is an example of the goal, not a model: never cite it in code or docs as the reason.

Code:
- Systems never call each other, not even in disguise (injected callables, pointers to systems, synchronous triggers):
  they talk through components, one-frame event entities and resources.
- Do not overuse ECS: entities only for what has an identity or comes in many copies; one of a kind is a resource in
  `registry.ctx()`; helpers, caches, GPU objects are plain classes.
- What every application needs stays in `Engine`, not duplicated in `Game` and the editor.
- Physics is our own XPBD with substeps: never propose physics libraries. Two solvers, CPU by default for what the game
  reads, GPU per object (`IsOnGpu`); never drop the CPU one. Cloth is distance-only; isometric bending is the upgrade if needed.
- Thousands of colliders would need one array per kind plus culling; today a solid is a pose plus a `std::variant` of shapes.
- Headers: Doxygen docs with the contract only (what, params, return, preconditions), never how. Comments in bodies are
  rare one-line reasons. Long reasons, numbers and papers go in `Docs/<Subject>.md`.
- Lambdas a few lines; a longer or recursive step is a named function in the unnamed namespace.
- Components carry their editor info as C++26 annotations through `VE_FIELD`, `VE_COMPONENT`, `VE_FIELD_AS`
  (`Core/Reflection/Annotations.h`), empty for clang-tidy, which cannot parse `[[=` yet. When Clang reads reflection,
  propose removing the macros.

Git and the machine:
- Commit finished, tested steps without asking, one per step, on a branch of its own (now `reflection`), never on `master`.
  Push, merge or rewrite history only when asked.
- Commit messages: one short English title, no body, no Co-Authored-By, no mention of Claude. This overrides any default
  attribution.
- Never commit the user's own files: `Assets/Default/Venezia_Huge.glb`, `ClaudeNotes.zip`,
  `ClaudeNotes/GameDesign-OpereImpossibili.md` (the design of the game stays out of this public repo).
- Never build or run tests unless asked, except at the end of each lesson or step: then build, run the unit tests, and
  commit if they pass. Unbuilt work stays uncommitted, and I say it was not built.
- Outside the repo: reading, searching and downloading are fine. Do not change the user's files outside the repo, global
  configuration or account connectors (installing GCC 16 was explicitly allowed).
- Never call anything ZURU here (connectors, SkillHub, ZURU skills, ZURU Deploy): see `no-zuru-tools-in-this-repo.md`.
- Never put the user's personal details in requests to outside services.

## Toolchain

- GCC 16.2 is required (CMake stops on older GCC) for `-freflection`. On the first computer it is the niXman build
  `x86_64-16.2.0-release-win32-seh-msvcrt-rt_v14-rev1.7z`, extracted to `C:\Users\franc\Tools\gcc-16.2.0\mingw64`. Another
  computer needs the same build: download it from the niXman/mingw-builds-binaries GitHub releases, check its sha256 against
  the release, and extract it (ask the user where).
- Build directory `cmake-build-gcc16`: Ninja, Debug, the GCC 16 `gcc`/`g++`, `CMAKE_EXPORT_COMPILE_COMMANDS=ON`.
  ```bash
  export PATH="/c/Users/franc/Tools/gcc-16.2.0/mingw64/bin:$PATH"
  cmake --build cmake-build-gcc16 --target Vishengine VishengineUnitTests
  cmake-build-gcc16/Tests/VishengineUnitTests.exe          # then --gtest_shuffle --gtest_random_seed=1, 2, 3
  ```
- clang-tidy is CLion's (`.../CLion 2025.3.3/bin/clang/win/x64/bin/clang-tidy.exe -p <db> --quiet file`). The GCC 16
  compile database must be copied to the scratchpad with `-fmodules-ts`, `-fmodule-mapper=...`, `-fdeps-format=p1689r5` and
  `-freflection` removed (sed), since clang does not know them. The code has no warnings; `performance-faster-string-find`
  in `.clang-tidy` is deprecated in LLVM 22 (a config warning, not fixed yet).
- GCC 16.2 has: reflection (`^^T`, `[:r:]`, `template for`, annotations), `optional<T&>`, `function_ref`,
  `inplace_vector`, `mdspan`, `#embed`; contracts with `-fcontracts`; `print`/`stacktrace` need `-lstdc++exp`. Not
  `hive`, not `import std`.

## Where the work stands (2026-12-23)

Branch `reflection`, pushed to `origin/reflection`. All 964 unit tests pass with GCC 16.2, also shuffled.

Done, in order: reflection lessons 1.x to 2.x (generic inspector over `entt::meta`, field infos, enums, actions, add/remove
from the inspector), then:
| Commit | What |
|---|---|
| e5468d1 | yyjson 0.13.0 (submodule `Libs/yyjson`) for the scene files, chosen by the numbers |
| d9bc8da | Lesson 3.2: `Name` and `Transform` registered, hidden in the inspector, which shows them in its own way |
| ecc1410 | Lesson 3.3: the operations of a component are a struct (`ComponentOperations<T>`: Add, CanAdd, Replace, optional Remove); the transform goes through `TransformUtils` |
| 7f2a9ee | Build with GCC 16 and C++26 reflection |
| 3faf97f | Lesson 3.4: `RegisterComponent<T, Ops>()` reads names, public fields, enums and annotations with reflection |

Decisions of the serialization so far (`Docs/Serialization.md`): JSON by name, with yyjson; the transform is saved
relative (the world transform is computed again on load); simulation state is not saved; read-only fields (as "Total") are
not saved; renaming a field or component in C++ breaks the files saved before (an "old name" in the field info, if ever needed).

Next lesson: **write the first scene file**. Walk the registered descriptions and write each component by name with yyjson,
wrapped in a class of `Core/`; skip read-only fields. Then, as later lessons:
1. Loading, with entity remapping (the idea of EnTT's `continuous_loader`, over meta).
2. A Load operation, distinct from Add with a value (`LightFactory::AddPointLight` makes a white light, while `PointLight{}` is black).
3. Registering `Relationship`: `Parent` remapped, `Children` not saved.
4. Registering `Camera` and `DirectionalLight`.
5. Asset references by path.
6. The game registering its own components.
Then the game library, rigid bodies (kind not decided: read the sources first, see `EngineAndGame.md`), and the Vulkan port.

Known and not fixed: the profiler tests fail under `--gtest_repeat` (global state).

The user still has to: point CLion's toolchain to GCC 16.2, update CLion to 2026.2 (which reads GCC 16 reflection), and
install GCC 16 on the other computer and for the game repo.
