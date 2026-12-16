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
inspector from showing them a second time, and from offering them in its menu. `Name` is the first.

`Transform` is not a component, but the value of `RelativeTransform`: it is registered as a type with its fields, so that
the file can hold its position, rotation and scale by name.

`RelativeTransform` and `Relationship` are not registered yet. Only `TransformUtils` changes them, because it keeps the
transforms to compute and the two sides of the hierarchy in step (`Architecture.TransformsAreOnlyChangedByTransformUtils`),
and the functions that `RegisterComponent` registers by default would change them with the registry directly.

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
