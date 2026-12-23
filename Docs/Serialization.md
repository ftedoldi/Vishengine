# Serialization

A scene is saved as the components that whoever made it decided, and nothing else. The rest the engine makes again by
itself, as it does when a component is added from the inspector: a rope is saved as its `Rope`, and the physics makes its
particles. The descriptions of `Docs/Reflection.md` say what there is to save.

## What is saved: the registered components

A component is saved if it is registered with `VE::Reflection::RegisterComponent`, and a field if it is registered with
it. What the systems compute (`WorldTransform`, `ParticleBody`, `OctreeLocation`) is not registered, and is not saved. A
field registered with a getter and no setter (the total of the loose particles) is computed from the others, and is not
saved either.

Some components are saved but shown by the editor in its own way: the name in the header of the inspector, the transform
in a section that edits the rotation in degrees, the hierarchy in its panel. `ComponentInfo::IsHiddenInInspector` keeps the
inspector from showing them a second time, and from offering them in its menu: `Name` and `RelativeTransform`.

## The transform: the relative one

What is saved is `RelativeTransform`, the transform relative to the parent, and not `WorldTransform`. The relative one is
what whoever made the scene decided (the rope three meters under the crane); the world one is computed from it by the
`TransformSystem`. Saving both would say the same thing twice, and a file corrected by hand could make them disagree. With the
relative one, moving the parent in the file moves its children, and a piece of a scene can be put under another parent
without computing anything again. For an entity without a parent the two are the same.

`Transform` is not a component, but the value of `RelativeTransform`: it is registered as a type with its fields, so that
the file can hold its position, rotation and scale by name. `RelativeTransform` is registered with operations that go
through `TransformUtils` (see "The operations of a type are a struct" in `Docs/Reflection.md`). `TransformUtils::AddTransform`
also adds the `WorldTransform` and the `Relationship` that the `TransformSystem` looks for, and marks the transform to
compute: the world transforms of what is loaded are computed in the next update, also when a scene is loaded while the
program runs, after `TransformSystem::Init`.

`Relationship` is not registered yet. Its `Parent` is an entity, whose number is not the same in the file and in the
registry that loads it, and its `Children` are the other side of the parents, which is not saved twice. Both come with the
loading.

## What is not saved: the state of the simulation

The particles of a cloth or a rope are made again by the physics, at rest where their entity is, as "Make again" does.
Saving a simulation halfway (particles, velocities, contacts) is a saved game: it holds what the engine computes, is loaded
by the same version of the game, and is better binary. It can be built on the same descriptions, if a game needs it.

## A text file, by name

A scene is a JSON file, chosen with the user on 2026-12-16. Each component is an object whose keys are the names of its
fields, as they are registered (`"Length": 2.0`), and not their order in the struct. A field added to a component then
takes its default in a file written before it, and a field that was removed is skipped, so a file outlives the changes of
the components of a game being made. It can be read and corrected by hand, and git shows what changed. A binary file is
smaller and faster, and can be made from the text one, when a finished game needs it.

## The library: yyjson

The scene files are read and written with yyjson (`Libs/yyjson`, release 0.13.0, MIT, one `.h` and one `.c`), and only
inside `Core`. The numbers that chose it, read on 2026-12-16:

| Library | Write (MB/s) | Read (MB/s) |
|---|---|---|
| Glaze | 1396 | 1200 |
| yyjson | 1023 | 1106 |
| RapidJSON | 289 | 416 |
| nlohmann/json | 86 | 81 |

From [json_performance](https://github.com/stephenberry/json_performance), June 8, 2025: MacBook Pro M1, one core, Clang 17.
The benchmark of [yyjson](https://github.com/ibireme/yyjson) (AMD EPYC 7R32, gcc 9.3, `twitter.json`) gives 1.72 GB/s
to read and 1.42 to write against 0.26 and 0.39 of RapidJSON, and measures only the generic tree of values (the DOM).

nlohmann/json is the simplest to read, and about 13 times slower than yyjson in the same benchmark. Glaze is the fastest,
because it reads into structs that the compiler knows; the components of a game are known here only by their
descriptions, at runtime, and would go through its generic tree, which that benchmark does not measure. yyjson is measured
in the way it is used here. Its API is in C, with documents freed by hand, which a class of `Core` hides.

These are the numbers of their authors, on other machines. The time to save and load a scene will be measured here, with the
code that walks the descriptions, which costs too.
