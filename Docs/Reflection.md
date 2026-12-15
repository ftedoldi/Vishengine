# Reflection

The components are described at runtime with `entt::meta` (`Core/Reflection.h`), so that the code that must work with all of
them, the inspector and the scene files, does not know their types. The engine and the game each register their own: the
engine never includes the game.

## Why a description, and not virtual functions

With a base class `Component` and virtual `Draw`, `Save` and `Load`, every component lists its fields once for each of them,
and every new operation is one more function in every component. A description lists the fields once, and each operation is
written once, in the engine. The components stay plain structs, without a pointer to a vtable.

## Why a change goes through a function registered with the type

A component is a description that a system reads when it hears of a change: `PhysicsSystem` makes a cloth again on
`on_update<Cloth>`, and a field written in place goes unheard. Only code that knows `T` can call `registry.replace<T>`, so each
type is registered with `ReplaceComponent<T>`, and `VE::Reflection::Replace` calls it by name. It captures nothing and belongs to
the type, as an entry of a vtable does; it is not a callback from one system into another. The same scheme, with
`std::function`, in Hirsch, "C++ Static Reflection, Part 2", 2023 (https://ph3at.github.io/posts/CPP-Static-Reflection-2),
whose editor writes in place and so would not be heard.

## The inspector replaces after the walk

`VE::Inspector::DrawComponents` walks the storages of the registry. Whoever hears a replacement may add a component of a
new type, and with it a storage, while they are walked; so the changed copies are kept and replaced once the walk is over.

## A copy, or what the component is

`type.from_void(storage.value(entity))` gives a `meta_any` that refers to the component; copying that `meta_any` copies the
component (`entt/core/any.hpp`, `request::copy`). The inspector changes the copy and replaces the component with it.

For a type that cannot be copied, that copy silently does nothing, so `RegisterComponent` and `ReplaceComponent` take only a
`std::copyable` type: the mistake is an error of the compiler instead of an inspector that edits nothing.

## Names are string literals

EnTT keeps the pointer to the name of a type or a field, not a copy. The inspector passes those names to ImGui as they are,
so as not to allocate a string for each field in each frame.
