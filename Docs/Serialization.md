# Scene files

A scene is saved as a text file, JSON with the extension `.scene`, in `Assets/Scenes`. The editor saves and opens it,
and the player and a game load it. In code: `Engine::SaveScene`, `Engine::OpenScene`.

A file has **what was decided by who made the scene**, and nothing that the engine can find again by itself: a rope is
saved as its length and its mass, not as its particles.

| Saved | Not saved |
|---|---|
| The registered components of every entity (see [Reflection.md](Reflection.md)) | What the systems compute: world transforms, particles, boxes |
| The transform relative to the parent, and the parent | The children: they are the same thing from the other side |
| The registered settings, as the gravity | What is of the program: the pause, the camera of the editor (`NotSavedTag`) |
| Which node of which model an entity shows | The triangles and the textures: they are read again from the model |

A scene opens with everything at rest: the state of the simulation is not in it.

## The format

Shortened:

    {
        "Version": 1,
        "Settings": {
            "PhysicsSettings": {
                "Gravity": [0.0, -9.81, 0.0],
                "Substeps": 10
            }
        },
        "Entities": [
            {
                "Id": 0,
                "Components": {
                    "Name": { "Value": "Curtain" },
                    "Cloth": { "Size": [2.0, 3.0], "Pins": "Edge" },
                    "RelativeTransform": { ... }
                }
            }
        ]
    }

Components and fields are there by name, so a file can be read and corrected by hand, and outlives the changes of the
code: a new field takes its default, and one that is gone is skipped. The `Id` is only a number that the other entities
of the file refer to. One number in place of a vector is that number in every place: `"Scale": 2`.

A scene that is saved, opened and saved again gives the same file. The entities are in the order of the hierarchy, and
the components in the order of their names, so git shows only what really changed.

## Opening a file

Each component is added as the inspector adds it, with what else it needs, then gets the values of the file. So there is
one way to make an object, whether it comes from the editor or from a file.

- **What is not a scene is refused**, and the scene that is open stays: broken JSON, a version that is newer than the
  program.
- **Inside a scene nothing is refused.** A component that the program does not know, a value of the wrong type, a parent
  that is not there: each is skipped, with a warning in the log. A value out of its limits is brought inside them.
- **A program without a component loses it.** The editor of the engine can open the scene of a game, but saves it
  without the components of the game: use the editor of the game.

Saving writes a new file first, then puts it in place of the old one: a program that dies halfway does not ruin the
scene.

## Models

An entity made from a model has a `ModelNode`: the file, relative to the folder of the assets, and the name of the node.
When a scene is opened, `ModelLoader::AddMissingMeshes` reads each model once and gives the meshes back. If the model
changed, the scene shows it as it is now; if it is gone, the entity stays without meshes, and still remembers it.

Meshes made by code (`MeshShapes`) are not saved. The ones of the cloths are made again by the engine.

## Where it is

`Core/Serialization/`: `SceneWriter` and `SceneReader` make and read the text, `FieldValues` writes and reads each type
of value, `SceneFile` is the file on the disk. The JSON library is [yyjson](https://github.com/ibireme/yyjson), and
nothing outside this folder knows it.
