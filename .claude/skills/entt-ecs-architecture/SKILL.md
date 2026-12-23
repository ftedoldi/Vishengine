---
name: entt-ecs-architecture
description: The ECS decisions of Vishengine and their reasons. Load it when writing, designing or refactoring anything that touches the registry - when to use ECS and when not to, components, independent systems, order of the frame, communication, resources, assets, lifecycle of entities, and how the physics fits in.
---

# ECS in Vishengine: what was decided

This is a record of decisions and of their reasons. It names nothing of our code on purpose. For the concrete frame, contracts and lifecycle see the architecture document in the docs folder; for the physics, its own document there.

ECS is a means: **the right solution is the simplest one that keeps the systems independent.** If a rule costs more than it gives, say so before applying it. When a discussion changes a decision, change it here.

The library is EnTT 4: check its headers before using a less common function, and never make up a signature.

## First question: is ECS needed at all?

The project had too many entities, components and systems for things that were one of a kind, and the user asked to stop that. Decide before creating anything:

| What you have to represent | Use |
|---|---|
| It has an identity, or there are many: somebody looks it up, changes it, links it | entities and components |
| At most one, used by several systems | a resource in the context of the registry |
| At most one, used by one system | a private member of that system |
| Work to do, produced and consumed | a list in a resource, emptied by who consumes it |
| What happened in this frame | a list in a resource, written from scratch by who produces it |
| A question waiting for an answer, one at a time | a resource with the request and the result |
| Several questions at the same time, today and not "maybe one day" | an entity with the request, then the answer on it |
| A GPU object, a cache, an external library | a plain class |
| A computation on a few values, or a cheap derived value | a free function |

**Signs of abuse**, all seen here:
- "destroy the previous one, create the new one": there is only one;
- a component with one writer and one reader, or on a single entity;
- a derived component that others compute again by themselves;
- an event nobody listens to; a system of one line, or that only empties the queue of another;
- an entity made only to hold a value;
- more new types than lines of new logic, above all for debug features. A debug ray was once two components, an entity and a system; it is now one line added to a list.

## Principles that are not negotiable

1. **A system does not call, include or know another system**, not even disguised as a stored callable, a pointer or an event delivered at once.
2. **The order of execution is only in the pipeline**, and each dependency in it has its reason written beside it.
3. **Components are only data**: no logic, no inheritance, no pointers to the registry or to other components.
4. **One source of truth, and one writer** for every derived value.
5. **Entities are referred to by id, and validated** before use.
6. **Destroying entities during the frame is deferred** to its end, with a tag.
7. **The engine does not know the editor.**

## Components

- Small structs: one concept, one writer. A component written by three systems is three components.
- What the user sets and what is derived from it are apart.
- A tag is for a rare or stable state; a state that changes at every frame on many entities is a field.
- Assets are referred to by handle, never by pointer. A component may know the type of an asset, not the stores.

## Systems

- A free function in a namespace when it has no state; a class when it has private state that justifies it: GPU objects, scratch memory, what only it remembers between frames. About half are classes, and that is fine.
- A new system needs all of these: it works on many entities or is a step with its own order, it has its own contract, and keeping it apart avoids a real coupling. Otherwise it is a function, or a line where that work is already done.
- Shared tools (GPU classes, the thread pool) are given to it. A system never is.
- **Each system states in its header what it reads and what it writes**, and a test compares that with its code. What is only read is taken as const.
- It works with no entities and without its optional resources.
- It relies on nothing that another system left behind, the state of the GPU recorder included: each pass sets what it needs.

## Communication

The simplest that is enough, in this order:

1. a component or a tag, when the data belongs to entities of the scene;
2. a resource, when it is unique or a list;
3. an entity with a request, only with several askers at once;
4. the event dispatcher, only at the borders (window, editor): always queued, delivered at the start of the frame, never in systems;
5. the signals of the registry, only to keep something outside in step with it (counts of references, spatial structures, the mirror on the GPU). Their listeners do bookkeeping: the real work waits for its turn.

## The frame

- Start (events, input, time), then the logic of the application, then the simulation, then what reads its result, then drawing and destroying. The start is the one point where events are delivered.
- **What every application needs is in the engine**, not repeated in the game and in the editor. An application only puts the phases in order and adds its own steps.
- The simulation belongs to the engine: every application simulates the same way, and the editor only pauses it.
- What simulates makes fixed steps; the real time is for cameras and interface. What is drawn is between the last two steps. The clock is given the time, so that tests drive it.
- A trivial step does not have to be a system.

## Engine and editor

- Panels do not know systems: they write components and resources, used in the next frame.
- When the renderer needs something of the editor, make the data general instead of importing the type of the editor.
- What only the editor queries, only the editor keeps up to date: a game does not pay for it.
- **The systems of a game run in the editor as in the game.** The game gives its pipeline to the application as one function, called in every frame before the simulation; the engine and the editor know nothing else of it.
- **A play leaves nothing behind.** The game is made at Play and destroyed at Stop, with all it remembers, and the scene goes back to the copy taken at Play, made as a scene file is. Meanwhile the scene is not saved: it is no longer the one that was edited.
- The game hears only the input that is meant for its viewport.
- The inspector does not know the types of the components: it shows what each one says of itself. A change there replaces the component, so that who listens hears it; an action on a component gets only the component, never the registry.
- **What can be saved can be edited**: the kinds of values that a component may have are in one list, and who saves them and who shows them both go through it, so that one without its widget does not compile. A limit that depends on another field is said in the description too, and is kept by the inspector and by who loads. The same holds for what is decided for a whole scene.
- **Who registers a type and who uses its description are apart**: only the first knows the type. A test keeps the second from including a component.
- A section of the inspector is written by hand only when it shows something that no component says: the direction of a light from its rotation, the meshes of an object. A component that is only missing an icon or a limit gets it in its description.

## Debug code

- **It is apart from the game, and the game does not know it**: only the pipeline that puts the frame in order does. Mixed in, it made the game hard to read.
- **It reads what the game publishes.** A system never draws a debug line, not even behind a flag: what it keeps inside and somebody wants to see, it publishes as data, valid until its next update, and a debug system draws it.
- What to show is said beside what is shown, not in it: no debug field in the components, the targets or the settings of the game.
- A debug view shows the result of the real computation, read back or drawn again from it, not the same test written a second time.

## One place for delicate changes

When a change requires remembering something else (a flag, a signal), one function does both and a test forbids the rest. So it is for transforms, for the components that others count or mirror (replaced or patched, never written into), and for what a visible object is made of (the factories, used by the importers too).

Before adding a state, check whether it already exists.

## Assets and resources

- Stores own the assets, and handles have a generation that recognizes a removed one. An asset goes with the last component that refers to it, or with whoever explicitly holds it.
- The stores are not in the context of the registry, which outlives the GPU device.
- An asset that changes shape keeps its place in the shared buffers, and who has a copy of its bounds notices.
- In systems a resource is looked up, not assumed, unless it is guaranteed. Adding a resource may move the others: do it before taking pointers.

## Saving a scene

- **What is saved is what whoever made the scene decided**: descriptions, not what the systems compute from them. The world transforms, the particles, the meshes, the shadow maps are made again. The state of a simulation is a saved game, which is another thing, and was not needed yet.
- **A type is saved because it is registered**, and the code that saves knows no type. The engine and the game register theirs in the same way.
- **By name, in text**: a file outlives the changes of the components, can be corrected by hand, and shows its changes in version control. So the order of what is written never depends on the run of the program, and a scene that is opened and saved again gives the same file.
- **Never the same thing twice**: of two values that can disagree, one is saved and the other is derived from it, and is marked so in the description. Of the hierarchy, only the parents.
- **Loading a component is adding it as the editor adds it, then changing it.** The factories stay the only ones that know what else the entity needs, a missing field is what it would be in a new component, and no operation is needed only for loading.
- **Entities are numbered in the file**, and every reference to an entity is translated. The identifiers of the registry mean nothing in another run.
- **An asset is a path and a name inside its file**, never a copy, never a position in a list that a new export changes. What is not found leaves its entity in place, with what it was looking for.
- **A mistake in a file skips the smallest thing, says it, and goes on; a file that is not a scene changes nothing.** The values are brought inside the limits that the editor keeps. The same when saving: one field that cannot be written does not cost the rest.
- **What the application makes for itself is marked**, so that it is neither saved nor taken away when another scene is opened: the camera of the editor.
- What a scene decides and is on no entity (the gravity) is a resource that is registered as saved. What belongs to the program (whether it is paused, the wait for the display) is not.

## Physics: the decisions

The details, the measurements and the papers are in the physics document: read it before touching the solvers.

- **Position based (XPBD) with substeps, written by us.** Never propose a physics library.
- **The physics is divided by what it promises, not by the hardware.** The *simulation* is on the CPU: the game reads it at once, it is precise, and it works on a server without a GPU. The *effects* are on the GPU: many particles that are only seen, that undergo the colliders and push nothing, and that are not there without a GPU. A flag that said "on the GPU" was tried and removed: it spoke of the machine, and what changed for the game was what it could do with the object.
- **Two systems, not one with branches**, and both solvers stay. The descriptions are common, a tag makes an object an effect, and an application without effects does not make their system. Objects of the two do not touch each other. Nothing of the effects comes back in a frame, except small answers that nobody waits for.
- **One direction**: the simulation publishes its colliders as data, the effects read them, never the other way. What the effects need must not cost the simulation anything.
- **They share only what is the same for both**: the descriptions, the shapes of the colliders, the settings, the constants, and the parts that decide without knowing the solver. The algorithms stay different. No interface over the two solvers, no switch to the GPU by itself above some quantity, no search for the same features in both.
- **What is new for the game (rigid bodies, joints, ropes that hold a load) goes in the simulation only.** The effects grow only for an effect that is really wanted.
- **Particles are not entities.** They are rows of flat arrays in a solver that does not know the scene. The object made of them is the entity, with a description; changing the object means replacing its description, which makes it again.
- **The solvers are split by who owns which data**, in parts that do not know each other. What the two share is written once.
- **The GPU contacts are not the CPU algorithm moved there**: the CPU solves one after the other, the GPU all at once, and is softer. They are tested against each other only where they must agree, and against the physics elsewhere.
- **A cloth is kept from going through itself, because nothing unties it afterwards**: its speed is limited, what it cannot follow carries it as a whole, and its fixed particles stay out of colliders. The prices are known and accepted.
- **Colliders are components that do not know the solvers.** Scenery is triangles, what moves is simple shapes. With thousands of them: one array for each kind, and culling.
- **The physics does not draw, and who draws does not know the solvers**: resources written from scratch say where things are.
- **Every property is tested against the physics it stands for** (a fall, a period, the momentum, the energy), not against numbers it once gave.
- Before inventing an algorithm, read primary sources, and say which part comes from where. When the search for contacts changes, measure all the scenes it was tuned on: what one likes made another ten to a hundred times slower.
- Rigid bodies for games are wanted later: do not start them unasked.

## Lifecycle

- While iterating, the current entity may be changed or destroyed; the iterated types are not added to or removed from others.
- Children and meshes follow their node when it is destroyed.

## Tests

- Test also with no entities, with resources missing, with an entity destroyed before it is used, with several events in one frame.
- A new constraint gets a test on the sources when it can have one. Break it on purpose once, to see that it is noticed.
