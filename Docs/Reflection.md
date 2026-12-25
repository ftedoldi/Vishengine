# Reflection

The inspector shows every component of an entity, and a scene file saves them, without knowing any of their types: they
work from a **description** of each component, made of its name, its fields, and how to add, change and remove it. So a
component is described once, in its own struct, and a new one, of the engine or of a game, needs no change in the editor
nor in the scene files.

The compiler writes the descriptions: the static reflection of C++26 reads the structs while the program is built.

## Describing a component

    #include "Core/Reflection/Annotations.h"

    struct VE_COMPONENT(.Description = "Floats up until it bursts.") Balloon {
        VE_FIELD(.Tooltip = "How fast it goes up", .Min = 0.f, .Max = 20.f, .Format = "%.2f m/s")
        float Lift{1.5f};

        VE_FIELD(.IsColor = true)
        glm::vec3 Color{1.f, 0.f, 0.f};
    };

    VE::Reflection::RegisterComponent<Balloon>();

Registering it once, before the first scene is loaded, is all: `Balloon` is in the menu of the inspector, with a widget
for each field, and in the scene files. The engine registers its own in `EngineReflection.cpp`; a game does it at the
start of `main` (see [Game.md](Game.md)).

Both annotations are optional. `Core/Reflection/Annotations.h` has all that they can say:

- `VE_FIELD`: label, tooltip, limits, format with the unit, group, whether three numbers are a color, whether the value
  is computed by the engine;
- `VE_COMPONENT`: label, a sentence on what it does, category (which gives it an icon), whether the inspector leaves it
  out.

A label that is not given is made from the name: `HalfExtents` is shown as "Half extents".

**What a field can be**: a `bool`, a `float`, a whole number of 32 bits, a vector of GLM, a rotation, a text, an enum,
an entity, or a struct registered with `RegisterFields`. A field of another type has no widget and is not saved: the log
says so.

**A name is part of the scene files.** Renaming a component makes the files saved before lose it, and so does renaming a
field, unless its description has the name that it had before (`.FormerName`).

## Components that need more

By default a component is added with its default values, and changed with `registry.replace()`, so that the systems that
listen hear of it. Some need more: a cloth needs a transform too, and an entity cannot be a rope and a cloth at the same
time. These are registered with operations of their own, a struct with four static functions:

    struct RopeOperations : VE::Reflection::ComponentOperations<Rope> {
        static void Add(entt::registry& registry, entt::entity entity);
        static bool CanAdd(const entt::registry& registry, entt::entity entity);
    };

    VE::Reflection::RegisterComponent<Rope, RopeOperations>();

`Replace` and `Remove` are the other two. The ones of the engine call the factories, so there is one place that knows
what each object needs.

Two more things are added to what `RegisterComponent` returns:

- a **computed value**, shown but neither changed nor saved: `.data<nullptr, &CountParticles>("Total")`;
- an **action**, a button of the inspector: `.func<&Function>("Name").custom<ActionInfo>(...)`. The function gets only
  the component, which is then replaced: it cannot reach the rest of the scene.

## Settings of the scene

What is decided once for the whole scene, as the gravity, is a resource and not a component.
`VE::Reflection::RegisterSettings<T>()` describes it in the same way: it is in the panel *Scene Settings* of the editor,
and in the scene file.

## How it works

| File in `Core/Reflection/` | What it does |
|---|---|
| `Annotations.h` | What can be written beside a component and its fields |
| `TypeReader.h` | Reads a type while compiling: its name, its public fields, its enums, the annotations |
| `Registration.h` | Puts what was read in the descriptions. For who knows a type: the engine, a game |
| `Reflection.h` | Finds the types and works with them at run time. For who does not know them: the inspector, the scene files |
| `EngineReflection.cpp` | Registers the components of the engine |

The descriptions are kept by `entt::meta`. They belong to the program, not to an `Engine`: they are written at the
start, and only read afterwards.

- The inspector changes a copy of a component, then replaces the component with it. So a change made there is heard as
  any other.
- The annotations are macros because clang-tidy cannot read them yet: for it they are empty. GCC needs `-freflection`,
  which CMake sets.
- The types that are a single value are in one list, `PlainFieldTypes`. To add one: its place in the list, a function
  that writes it and one that reads it in `Core/Serialization/FieldValues.cpp`, and its widget in
  `Editor/Panels/FieldWidgets.cpp`. Without them it does not compile.
