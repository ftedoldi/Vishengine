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

The scale has no limits in the file, though the inspector keeps it above 0: the nodes of a mirrored model have a negative one, and would
come back different.

## The hierarchy: only the parents

`Relationship` holds the two sides of the hierarchy. The file has only the `Parent`: the `Children` are the same thing said
from the other side, and a file corrected by hand could make the two disagree. A field of that kind is marked as derived
(`FieldInfo::IsDerived`): it can be read, not changed, and is not saved, as a field registered with a getter alone.

The parent is given back by `TransformUtils::SetParent`, which writes both sides. It refuses an entity that would be under
itself: a file written by hand can ask for it, and who walks up the hierarchy would never stop.

The order of the children is not said by the parents. So the entities are written in the order of the hierarchy, each
followed by its children, and the children are attached in the order of the file. The file then reads as the hierarchy of the
editor, and one that is read and written again stays the same, byte by byte.

## The settings of the scene

The gravity, the friction and the substeps are decided by whoever makes the scene, and are on no entity: `PhysicsSettings` is one
of a kind, a resource in the context of the registry. Such a type is registered with `VE::Reflection::RegisterSettings`, which
describes its fields as those of a component, and with them two functions that find it and change it, for the same reason as
the ones of the components: only code that knows `T` can ask the context for it. The file has them under `Settings`, by name.

They are changed in their place, since a reference to a resource may be held. What the file does not have, a field or all the
settings, takes its default, and not the value that the scene before had: a scene is the same whatever was open before it. What belongs to the program and not to the scene is not registered: whether the simulation is
paused, the wait for the display.

## The models: which node, not the triangles

What draws an entity are its meshes and their materials, which are in the file of the model and must not be copied in the scene:
the scene would be as large, and would not see the model change. So each entity made from a model has a `ModelNode`: the file of the
model and the node that it shows. `ModelLoader::ImportModel` adds it, the scene saves it as any other component, and
`ModelLoader::AddMissingMeshes` gives their meshes to the entities that have one and are not drawn yet, reading each model once.
The entity stays the owner of the rest: it can be moved, renamed, put under another one, or removed, and the model is not asked.

- The **file** is named from the directory of the assets, with slashes (`Paths::NameAsset`), so that a scene works on another
  computer. A model that is somewhere else has its whole path, which works only here.
- The **node** is named with its name, and with which one it is among those with the same name, because a glTF file may
  repeat them. The place in the list of the nodes would be simpler, but a model that is exported again with one more object moves
  all of them, and each entity would show the mesh of another.
- A model or a node that is **not there any more** leaves its entity without meshes, with the reason in the log, and with its
  `ModelNode`: saving the scene again does not lose what it was.
- What is made **by code** (`MeshShapes`) has no `ModelNode`, and is saved without its meshes. The mesh of a cloth needs nothing:
  it is made again from the `Cloth`.

A mesh collider can be added to an entity that has a `ModelNode` and no meshes yet: in a file it comes before they are made.

## The components of a game

A game registers its components before a scene that has them is loaded. `EditorApplication` and `Game` load the first one in their
constructor, so it is the first thing that `main` does:

    VE::Reflection::RegisterComponent<Creature>();
    EditorApplication editor{CommandLine::GetScenePath(argc, argv), StartGame};
    editor.Run();

The second argument starts the systems of the game: see [Game.md](Game.md).

The descriptions belong to the program and not to an `Engine`, which adds its own to them.

From then on a scene has them as those of the engine, with no other line: the writer and the reader know no type of
component. A field can be a `bool`, a `float`, a whole number of 32 bits, a vector of `glm`, a rotation, a text, an enum, an
entity, or a struct registered with `RegisterFields` (`VE::Reflection::PlainFieldTypes`). A field of another type is not saved, and
the log says it at every saving. A new type of value needs one function that writes it, one that reads it, one that draws it in
the inspector, and its name in that list.

A program that does not have a component skips it with a warning: the editor of the engine can open the scene of a game, but
what it saves is without the components of the game. The editor of a game registers them too.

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

## The form of a file

    {
        "Version": 1,
        "Settings": {
            "PhysicsSettings": {
                "Gravity": [0.0, -9.81, 0.0],
                ...
        },
        "Entities": [
            {
                "Id": 0,
                "Components": {
                    "Name": {
                        "Value": "Crane"
                    },
                    ...

- **An entity has a number, and the others refer to it by that.** The identifiers of EnTT cannot be used: they say which slot
  an entity took in one run of the program. The reader makes all the entities first, keeps which one stands for each number, and
  translates every field that is an `entt::entity` (`Core/Serialization/FieldValues.cpp`). It is what the `continuous_loader`
  of EnTT does (`entt/entity/snapshot.hpp`, and "Continuous loader" in its `docs/md/entity.md`), which needs to know the types of the
  components while compiling, and reads them in the order in which they were written, not by name.
- **The number is written, and is not the place in the list**: taking an entity out by hand does not move the others.
- **The components are in the order of their names.** The registry keeps them in the order in which they were first used, which
  changes from one run to the next, and git would show changes that are not there.
- **A vector is on one line.** The library writes each number of a list on a line of its own, and a transform took fifteen: the
  text of a vector is made here, with the numbers written by the library.
- **The numbers are the shortest that give back the same `float`**, so a scene is the same to the last bit after it was saved.
- `Version` is the version of this form, not of the components: a program does not read a file of a later one.

## Reading: a component is added, then changed

A component of a file is added as the inspector adds it (`Reflection::Add`), then its fields are changed with what the file
has, then it is replaced (`Reflection::Replace`). Three things come from it, with no operation of its own for the loading:

- the entity gets what else the component needs, because the functions of the factories do it: a sphere comes with the box to
  pick it with, as large as the sphere of the file;
- a field that the file does not have is what it would be in a component just added, and not the default of its struct: a point
  light is white, while `PointLight{}` is black;
- a component that another one brought (the transform, which a rope adds) is only changed.

The price is that who listens hears of a component twice. It is cheap where it matters: the physics looks at what changed once
in a frame.

The rules of `CanAdd` hold for a file too: a rope and a cloth cannot be on one entity. A component may need another one of
the same entity (the mark of the effects needs something made of particles), and the order in the file says nothing: what
cannot be added is tried again after the others, until nothing more can.

## A file written by hand, or by another version

What is not a scene is refused before anything is made: a mistake in the JSON, with its line, a later version, two entities with the
same number. Inside a scene nothing is refused: a component or a field that this program does not have, a value of another
type, a parent that is not there are skipped, each with a warning in the log. A number out of the limits that the inspector
keeps (`FieldInfo::Min` and `Max`) is brought inside them: of a rope of no segments the physics makes nothing, without a word. A
rotation whose length is not 1 is normalized; one that is right is not touched, or its last bit would change at every opening.

The same when writing: a field whose type has no form in a file is left out with a warning, and so is a number that is not one.
A text that is not valid Unicode, which a name that was cut may be, is written as it is. Nothing of these keeps a scene from
being saved: whoever presses Save must not lose the rest.

## The file on the disk

A scene is written in a file beside the one that is there, which then takes its place (`Core/Serialization/SceneFile.cpp`). A
program that dies while it saves, or a disk that is full, leaves the scene of before, and not half of the new one.

`Engine::OpenScene` reads the new scene before it takes the old one away: a file that is not a scene leaves the one that is
open. The entities of the old one go before the meshes of the new one are made, so that the two are never on the GPU together. Its
cameras go too, and an application that looks through one of them has to take one of the new scene.

What the engine makes for a scene is made again and not saved: the shadow map goes to the first directional light.
`Engine::Render` looks at it in every frame, so it also passes to another light when the one that has it is taken away. A scene
file has its own lights, so the default ones are added only to a model.

The game looks through the first camera of the scene, and through one of its own, at the origin, when there is none.

## What is not of the scene

The camera of the editor has a transform, as everything else, and would end up in the file. `NotSavedTag` marks what the application
makes for itself. The entities that draw a mesh, the views and the shadow maps need no mark: they have no registered component.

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

These are the numbers of their authors, on other machines. Here the code that walks the descriptions costs too.

## What it costs here

Ryzen 7 7745HX, Release, GCC 16.2, one thread, the disk not included (`Benchmarks/Serialization`, 2026-12-23). Each entity has a
name and a transform, one in ten has nine children, one in ten is a sphere that stops the particles:

| Entities | Text | Write | Read |
|---|---|---|---|
| 1,000 | 0.55 MB | 1.0 ms | 2.2 ms |
| 10,000 | 5.6 MB | 10 ms | 22 ms |
| 100,000 | 56 MB | 107 ms | 230 ms |

It grows with the entities, and is not worth more work: a real scene waits for its models. The largest one at hand (33,028 nodes,
86,371 meshes drawn, a model of 376 MB) takes 0.5 s to save and 14.7 s to open in Debug, where importing the model alone takes
12.1 s. Its text is 24 MB. What is drawn afterwards is the same to the last bit.
