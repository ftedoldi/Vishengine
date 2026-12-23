# The game to sell, and the engine under it

Discussed with the user on 2026-12-10.

## What the user wants

To make a game with Vishengine and sell it. Cloth and particles are a pillar of it, not all of it: rigid bodies and many
other features will be added. The engine stays generic, and the game is built on top of it.

## How the idea was chosen

1. Selling the engine itself was ruled out: nobody buys a new general engine against free Unity, Unreal and Godot. What has
   value is the XPBD solver and the GPU-driven rendering of many instances (240,000 constraints in 0.46 ms on the GPU; 1000
   cloths of 441 particles in 5.2 ms, see `Docs/Physics.md`).
2. The user liked three directions: physics puzzle or sandbox with ropes and cloth, granular materials and fluids, huge hordes.
3. Concepts built only on cloth and particles (nets against a swarm, a spider web, sand dunes, a flock of sheep) were too
   narrow: the user wants a game that also needs rigid bodies and more.
4. Broader concepts (siege engines, a ship in a storm, a building site, mountain rescue) were judged not original enough.
5. Three studied concepts: **Opere Impossibili** (moving impossible loads with ropes and crowds, from real history), **Pupi**
   (an action game where you work the strings of a knight marionette, from the Sicilian Opera dei pupi), **Tende nel vento**
   (a colony on a windy planet built only from tensile structures). The user chose Opere Impossibili ("figata fighissima").
   Its design is in `GameDesign-OpereImpossibili.md`.

## How the game sits on the engine (my proposal, agreed in principle)

- The game is a library on top of `VishengineCore`, exactly like the editor: its own components, resources and systems,
  put in the phases of `Engine` by its application. The engine never knows the game; extend `ArchitectureTests` to check it.
- No scripting language for now: the C++ ECS systems are the scripting. What changes without recompiling is data: levels,
  tuning (rope strength, friction, workers' strength and fatigue, budgets), the historical cards. Lua in a sandbox only if
  Workshop mods need logic; a hot-reloaded game DLL before any script, if compile times become the bottleneck.
- Test for where a feature goes: if another game would use it, it is the engine's.
  - Engine: rigid bodies, joints, cable joints, pulleys and capstans as constraints, friction materials (wet), fracture,
    ground that yields, base crowd agents, audio, game UI, input mapping, scene serialization.
  - Game: workers (fatigue, signals, crews), monuments and their fragility, scoring, budget, levels, historical cards.
- What the engine lacks for this (checked in the code on 2026-12-10):
  1. Component reflection, so that the game registers its components and the engine saves, loads and shows them in the
     inspector without knowing them: `entt::meta`.
  2. Saving and loading a scene: there is no serialization today, only model import through Assimp.
  3. An editor that knows the game: first a second executable linking Editor and Game at compile time
     (`OpereImpossibiliEditor`); a DLL loaded at runtime only later.
- Proposed order: reflection and serialization; the game library with its first component and its editor; rigid bodies and
  cable joints; the first prototype (a block on a ramp).

## Open

- Decided 2026-12-14: the game lives in a private repo, with the engine as a submodule. The design stays out of this
  public repo.
- Decided 2026-12-14: this comes before the Vulkan port, starting with reflection and serialization, taught as lessons.
- **The kind of rigid bodies is not decided.** On 2026-12-10 I suggested XPBD bodies in the same solver as the particles
  (Mueller et al., "Detailed Rigid Body Simulation with Extended Position Based Dynamics", 2020) and Mueller et al.,
  "Cable Joints", 2018, both from memory. This contradicts the earlier analysis of 2026-12-04 in `memory/physics-own-xpbd.md`
  (body-based XPBD needs a narrow phase and a sequential solver; two engine authors who shipped it moved their contacts to
  an impulse solver, TGS Soft; the 2020 paper has not been read yet). Read the sources before choosing, as
  `memory/read-the-literature-before-inventing.md` says.
