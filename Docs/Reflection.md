# Reflection

The components are described at runtime with `entt::meta` (`Core/Reflection/`), so that the code that must work with all of
them, the inspector and the scene files, does not know their types. The engine and the game each register their own: the
engine never includes the game.

## Why a description, and not virtual functions

With a base class `Component` and virtual `Draw`, `Save` and `Load`, every component lists its fields once for each of them,
and every new operation is one more function in every component. A description lists the fields once, and each operation is
written once, in the engine. The components stay plain structs, without a pointer to a vtable.

## Who registers knows the types, who uses the descriptions does not

They are two headers. `Core/Reflection/Registration.h` has what registers a type (`RegisterComponent`, `RegisterFields`,
`RegisterSettings`, the operations): it is included by the registrations of the engine and by a game, and it brings the reflection of
the compiler with it. `Core/Reflection/Reflection.h` has what is asked of the registered types while the program runs: find them, find
what the editor needs to know of them, add, replace and remove. The inspector and the scene files include only this one
(`Architecture.WhoReadsTheDescriptionsDoesNotKnowTheTypes`), so a new component never asks for a change there.

## Why a change goes through a function registered with the type

A component is a description that a system reads when it hears of a change: `PhysicsSystem` makes a cloth again on
`on_update<Cloth>`, and a field written in place goes unheard. Only code that knows `T` can call `registry.replace<T>`, so each
type is registered with a function that replaces it, `ComponentOperations<T>::Replace` by default, and
`VE::Reflection::Replace` calls it by name. It captures nothing and belongs to
the type, as an entry of a vtable does; it is not a callback from one system into another. The same scheme, with
`std::function`, in Hirsch, "C++ Static Reflection, Part 2", 2023 (https://ph3at.github.io/posts/CPP-Static-Reflection-2),
whose editor writes in place and so would not be heard.

## Removing goes through a function registered with the type too

Only code that knows `T` can call `registry.remove<T>`, so `RegisterComponent` registers a function that removes it beside
the one that replaces it, and `VE::Reflection::Remove` calls it by name, for the reason above. A component whose operations
have no `Remove` cannot be removed, and the inspector does not offer it: see the transform, below.

## Adding goes through a function registered with the type, and so does the question whether it can

`registry.emplace<T>` too needs `T`, so `RegisterComponent` registers two more functions: one that adds the component, and
one that tells whether the entity can have it. By default `ComponentOperations<T>::Add` emplaces `T{}`, and `CanAdd` says yes
when the entity has no `T`.

A component may need more than itself. A cloth needs a transform and a small box to be picked with, and an entity is at most
one object made of particles, because its `ParticleBody` says where they are. A list of the types that come with a component
would not be enough: the box of a cloth has a size, which the factory decides. So the type is registered with the functions
that already know it: `PhysicsFactory::AddRope`, `AddCloth` and `AddLooseParticles`, and
`PhysicsFactory::CanAddParticleObject` for all three, so the rule is in one place.

## The operations of a type are a struct

The four functions are the static functions of one struct, a template argument of `RegisterComponent`:
`ComponentOperations<T>` by default, and for a component that must be changed in another way a struct of its own, which
derives from it and hides only the functions that change (`ParticleObjectOperations` in `EngineReflection.cpp`). The
functions are found by name, and a concept (`ComponentOperationsOf`) makes a missing one an error at the call of
`RegisterComponent`. They were first template arguments one by one (`RegisterComponent<T, Add, CanAdd>`): with one more
there, nobody could tell which was which, and changing the last meant writing all those before it.

They are template arguments, and not functions registered after `RegisterComponent`. EnTT keeps a second function with the
same identifier as an overload of the first (`func` of `basic_meta_factory`), and calls the first whose arguments match, so
the default would win.

A shape that stops the particles is changed and removed by the factory too, and not only added: the box that its entity is
picked with holds all the shapes, and must follow (`ShapeOperations`). The mark of an effect of the physics can be added only
to what is made of particles, which its factory says too (`PhysicsFactory::CanAddEffect`).

The transform is the case that asked for it. Only `TransformUtils` changes it
(`Architecture.TransformsAreOnlyChangedByTransformUtils`): it marks the transform to compute, without which the
`TransformSystem`, which computes only the marked ones, leaves the entity where it was; and it keeps the two sides of the
hierarchy in step. So `TransformOperations` (`TransformReflection.cpp`) does not derive from `ComponentOperations`, whose
functions would go to the registry: it adds with `TransformUtils::AddTransform`, replaces with `SetRelativeTransform`, and
has no `Remove`, because `TransformUtils` has no way to take an entity out of the hierarchy.

The menu lists the registered types in the order of their labels. EnTT keeps them in a hash map, whose order changes as types
are added.

## The inspector replaces and removes after the walk

`VE::Inspector::DrawComponents` walks the storages of the registry. Whoever hears a replacement or a removal may add a
component of a new type, and with it a storage, while they are walked; so the changed copies and the types to remove are
kept, and replaced and removed once the walk is over. The replacements come first: `registry.remove` does nothing to a
component that a listener has already taken away, `registry.replace` would assert.

## A copy, or what the component is

`type.from_void(storage.value(entity))` gives a `meta_any` that refers to the component; copying that `meta_any` copies the
component (`entt/core/any.hpp`, `request::copy`). The inspector changes the copy and replaces the component with it.

For a type that cannot be copied, that copy silently does nothing, so `RegisterComponent` and `ComponentOperations` take only a
`std::copyable` type: the mistake is an error of the compiler instead of an inspector that edits nothing.

## The compiler fills the descriptions

The descriptions were first written by hand, a line for each field (`.data<&Rope::Length>("Length")`) and one for its info
right after it (`.custom<FieldInfo>(...)`): the name twice, and an info one line too low attached to the wrong field without
a word from the compiler. Since GCC 16 has the static reflection of C++26 (P2996, with `-freflection`), `RegisterComponent`
reads the type instead (`Core/Reflection/TypeReader.h`): its name (`identifier_of`), its public fields in their order
(`nonstatic_data_members_of` with `access_context::unprivileged`), the enum of a field with its enumerators
(`enumerators_of`), and what the type and each field are annotated with (`annotations_of_with_type`, P3394). Chosen with the
user on 2026-12-16, after asking whether the registration had to be this long; the projects that keep it short have a code
generator or a language with reflection, and C++ now has one.

The editor's info is written next to what it describes, as an annotation: `VE_COMPONENT(...)` between `struct` and the name,
`VE_FIELD(...)` before a field, `VE_FIELD_AS(constant)` for an info that several fields share (`Components/Physics/PhysicsFieldInfos.h`).
They are macros only because clang-tidy, with Clang 22, cannot read an annotation, and stops at the first one with an error
for the whole file; the components are included almost everywhere, so it would have checked almost nothing. For it the
macros are empty, and `TypeReader.h` and the definitions of `RegisterComponent` and `RegisterFields` are behind
`__cpp_impl_reflection`, so that it sees them only declared. Upstream Clang is expected to read the reflection around its version 25
(https://github.com/llvm/llvm-project/issues/148123): then the macros become the annotations they stand for, and nothing
else changes. The way kept as the alternative wrote the infos beside the registration (`.Field<^^Rope::Length>({...})`),
with the reflection only in the files of the registrations.

A value of an annotation must be usable as a template argument, which a pointer to a string literal is not, so the texts of
`FieldInfo` and `ComponentInfo` are arrays of characters, which a string literal initializes; a text too long for its array
is an error of the compiler. A label not given is the name in words, made while compiling: "HalfSize" is "Half size" for a
field, "PointLight" is "Point Light" for a component.

The names are made static strings while compiling (`define_static_string`): EnTT keeps the pointer to the name of a type or
a field, not a copy, and the inspector passes those names to ImGui as they are, so as not to allocate a string for each
field in each frame.

A field is named in a file after its name in C++, so renaming a field or a component breaks the files saved before. If it
must happen, the info of the field will carry its former name.

## What the editor knows of a field travels with its description

A label, a tooltip, the limits and the unit of a field are attached to its description with `custom<FieldInfo>()`, from its
annotation: EnTT keeps any value with any part of a description and gives it back with `field.custom()` (`entt/meta/factory.hpp`). A
table of its own, kept by the editor beside the registrations, would be written by whoever adds a field to a component and
remembered nowhere else. `FieldInfo` is in `Core` and not in the editor, because the game registers its components, and it
does not depend on the editor.

One `FieldInfo` serves every kind of field, and each widget takes what it needs from it: a checkbox has no limits, a count
reads the limits as whole numbers. One struct for each kind would make the registration choose the right one, for a gain of
a few bytes kept once for each field of the program. Min and Max both 0 mean no limits, as for `EditorWidgets::FloatProperty`,
which clamps only when it is given some. The unit is in the format (`"%.3f kg"`), as the inspector written by hand does.
The letter of an axis resets its coordinate to 0, moved inside the limits: the half size of a box goes to a millimeter, its
smallest, and the size of a cloth to a centimeter.

## A limit that is another field

The near plane of a camera must stay before the far one. The inspector written by hand passed one as the limit of the other. The
annotation says it with the name of the field: `.Below = "FarPlaneZDistance"`, and `.Above` on the other side. A name is a text,
which nobody checks when it is misspelled, so `TypeReader::DescribeFields` asks the type whether it has such a field, and the
program does not compile when it has not.

`VE::Reflection::FindLimits` is the only one that knows what the limits of a field are, for the inspector and for the scene
files. The reader of a scene applies them after it has read all the fields of an object: the near plane comes first in the file,
and would be compared with the default far plane instead of the one of the file.

The other way was an operation of the component that sets the two apart when it is replaced. It would have been code in each
component with such a pair, and the inspector would have found out only after the user let the value go too far.

## An enum is the list of its values

The values of an enum are registered as constants of the enum's meta type, as the documentation of EnTT does
(`docs/md/meta.md`, "Named constants and enums"), by `RegisterFields` for the enum of each field, in the order the
reflection gives them, that of their declaration.

The inspector shows the field as a choice among those names, and finds the chosen one by comparing the value of the field
with each constant, as `meta_any`s. It never turns a value into a number: an enum whose values are not 0, 1, 2... (a mask,
a value that was taken out) is shown as well, and a value that is not among them is shown as no choice.

The names are gathered in an array on the stack in each frame, so as not to allocate. An enum with more than 32 values is
shown read-only; those of our components have four at most.

## A vector of two is one field, along the axes it lies on

`Cloth::Size` and `Cloth::Segments` are a `glm::vec2` and a `glm::uvec2` whose second coordinate is along Z. The inspector
shows each as one row with a field for each coordinate, named after its axis (`FieldInfo::Axes`, `"XZ"`) and colored like
it, as `Vec3Property` does. The other way kept the rows that the inspector written by hand has (Width, Length, Squares
along X, Squares along Z), with each coordinate registered as a field of its own through a getter and a setter: eight small
functions for one component, and a description, and so a saved file, that is no longer the struct. Chosen with the user on
2026-12-15.

`LooseParticles::Counts` is a `glm::uvec3`, one row with X, Y and Z. A vector of three has no `FieldInfo::Axes`: the three
axes are those of its entity.

## What can be saved can be edited

The types of the fields that are one value are in one list, `VE::Reflection::PlainFieldTypes`. The scene files have a function that
writes and one that reads each of them, the inspector has one that draws it (`Draw` in `Editor/Panels/FieldWidgets.cpp`), and all of
them go through that list with `VE::Reflection::VisitPlainValue`: a type that is added to it without its three functions does not
compile. The two lists were apart at first, and the inspector said "No widget for this type" of kinds of fields that a scene could save.

- A **rotation** is shown in degrees around the three axes. Many degrees describe the same rotation, and finding them again in
  every frame makes the numbers jump while they are dragged. So `EditorWidgets::RotationProperty` keeps the ones that were
  written, with the state that ImGui has for each widget, as long as the rotation is the one they gave. The transform section uses
  the same widget, and has no state of its own any more.
- An **entity** is shown with its name. The user drags another one on it from the hierarchy, or takes it away. For this the
  hierarchy selects a row when the button is released and not when it is pressed: otherwise the inspector would show the dragged
  entity, and the field to drop it on would be gone.
- A **struct** that is registered with `RegisterFields` is shown with its fields under its name.
- The **settings of the scene**, registered with `RegisterSettings`, are in the panel *Scene Settings*, with the sections and the
  widgets of the components (`VE::Inspector::DrawSettings`). They were a menu written by hand, with limits of its own, that did not show
  the origin of the physics, which is saved. Settings that the scene does not have, as the ones of a game in a new scene, are
  shown with their default, and are added when the user changes them.

## A value computed from the fields is a field that can only be read

The inspector written by hand showed how many loose particles there are, which no field holds. It is registered as a field
with a getter and no setter (`data<nullptr, &CountParticles>`), which EnTT marks as const (`is_const` of `meta_data`), and
the inspector shows it with the widget of its type, disabled. It is part of the description, and the inspector needs nothing of its
own for it. A scene file does not have it either: it is computed from the others. The reflection does not see it, so it is
registered by hand on the factory that `RegisterComponent` returns, after the fields.

A field that is there, and that the engine finds from something else, is of the same kind: the `Children` of `Relationship`
are the other side of the parents. It is marked with `FieldInfo::IsDerived`, and `TypeReader::DescribeFields` registers it with a
getter alone.

## A component says what it is for, the editor how that looks

`ComponentInfo` is the annotation of the type, attached to its description right after its name. It holds the label
of the section and a `ComponentCategory`, not an icon and a color: `ComponentInfo` is in `Core`, which does not know the
icons and the colors of the editor, and the game registers its components without depending on the editor. The inspector
turns the category into an icon and a color (`LookOf` in `Editor/Panels/Inspector.cpp`), those that the inspector written by hand
gives to the physics. Only the categories of what is registered exist. The two lights have a category each, because they have
an icon each, and so has the camera. The mesh collider had the icon of the meshes in the inspector written by hand, and now
has the one of the physics.

A color is a `glm::vec3` with `FieldInfo::IsColor`: the type does not say it, and a position is a `glm::vec3` too.

`ComponentInfo::Description` is a sentence shown above the fields. The plane and the mesh collider have no fields: what they
do is all the inspector can say of them, and their section has no table.

The groups of fields are in `FieldInfo::Group`, one for each field, so that a group needs no description of its own: the
inspector draws the fields without a group first, then walks the others in the order they are declared and starts a table
under a title where the group changes. So the fields of a group are declared one after the other, and may come before the
fields without one (the compliances of `Cloth`).

## An action changes the component, and the component is replaced

A button of the inspector, as "Make again" of the cloth, is a function registered with `func<>()` and an `ActionInfo`. Its
only parameter is a reference to the component: EnTT takes a free function whose first parameter is the type as a member
function of it (`meta_function_descriptor` in `entt/meta/utility.hpp`), called on the copy that the inspector edits. Then
the copy is replaced, as after a field was changed, and whoever listens hears it.

An action does not get the registry or the entity. With them it could change other components and call into what the
systems do; with the component alone it can only change the component, and what follows is decided by who listens, as for
any other change: the systems talk through components, not by calling each other. So "Make again" is a function that changes nothing: the
replacement it brings is what makes `PhysicsSystem` make the cloth again.

The replace and remove functions of `RegisterComponent` are not buttons: they have no `ActionInfo`. A function registered
with an `ActionInfo` that cannot be called on the component alone does nothing when its button is pressed.

## The descriptions are global

`entt::meta` keeps the descriptions in a context that EnTT finds through `entt::locator<entt::meta_ctx>` unless it is given
another (`entt/meta/factory.hpp`): state of the whole program. It is the third that the project allows, after `Log` and
`Profiler`, chosen with the user on 2026-12-15. The descriptions are written at startup and only read afterwards, as the type
information of the compiler. A context of `Engine`, given to every call, would have taken the global state away, but a call
that forgot it would have found the global context empty, and a registered type would have looked unregistered without an
error. The cost of the global context is in the tests: one that registers a type resets it with `entt::meta_reset`.

## The engine registers its components when it starts

`VE::Reflection::RegisterEngineComponents` (`Core/Reflection/EngineReflection.cpp`) registers the components of the engine, and the
constructor of `Engine` calls it, so that the editor, the player and the game all have them. The game registers its own
before it makes its application, which loads the first scene in its constructor. Registering again what is registered changes nothing: EnTT keeps a field or a function that is
there already with the same functions (`data` and `func` of `basic_meta_factory`), so a second `Engine` in the same program,
as in the tests, adds nothing twice.
