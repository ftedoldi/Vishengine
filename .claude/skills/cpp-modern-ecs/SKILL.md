---
name: cpp-modern-ecs
description: The C++ decisions of Vishengine and their reasons. Load it whenever you write, review or refactor C++ here, also when the request does not mention style, for a new class, a signature, ownership, const, headers, templates, errors, threads, or which C++23/26 feature to use. It replaces generic C++ skills in this project.
---

# C++ in Vishengine: what was decided

This is a record of decisions and of their reasons. It names nothing of our code on purpose: names change, decisions stay. For how something is done today, read the code; for what the big parts do, and why they are made so, read the documents in the docs folder.

When a discussion changes a decision, change it here. If a rule costs more than it gives in a specific case, say so before applying it.

The base is the C++ Core Guidelines, without the parts written for object-oriented code, in the newest standard the compiler has (C++26). The goal is simple, correct and fast code for a huge number of simple things.

**Who wins.** For components, resources and the shape of a system, the ECS skills win over this one. For everything else this one wins over generic C++ skills and over the Core Guidelines. Third-party code is never reviewed nor changed. Tests follow the same rules, relaxed only where a library asks for it.

## What we do not use, and what we use instead

| Not used | Why | Instead |
|---|---|---|
| Class hierarchies | What varies in a scene is which components a thing has, not its class. The panels of the editor are the only interface: ask before adding a second | See "When something varies" |
| Shared ownership (`shared_ptr`) | It hides who owns, and keeps removed things alive | One owner. What several things share is an asset, referred to by a handle that recognizes a removed one |
| Friend classes | A friend sees all of a class. The need for one says that something is in the wrong place | Give the thing to one owner, or make what is asked a public function that means something to anyone and is safe to call |
| Forward declarations to save an include | They were everywhere and hid what a header needs. The user prefers "include what you need" | See "Headers and files" |
| Getters and setters on plain data | A getter in front of a field that anybody may set protects nothing | Public fields |
| A class around behavior without state | Nothing to protect | A free function in a namespace |
| `const` data members | They take away assignment and moving, and the ECS moves components | Make the object `const` |
| Exceptions for a failure the program goes on from | See "Errors" | `std::expected` |
| Strong types for units | They would be unwrapped at every line of maths | The unit is in the name |
| Mutable globals and statics | Hidden dependencies. Three exist: the log, the profiler, and the runtime descriptions of the components, which are written at startup and then only read. Ask before a fourth | A member, or a resource |
| Pimpl to hide a library | An allocation and a second list of functions that nobody asked for | Include it |

## When something varies

- **A closed set of kinds in one list**: a variant with one struct for each kind, each with only its own fields, and a visit over overloads. An enum with the fields of all kinds in one struct was tried and rejected: nothing stops one kind from having the fields of another, and a forgotten kind is only a warning. The variant costs the same.
- **The same code for different types**: a template constrained by a concept, with what differs in a traits specialization next to each type, as `std::hash` does. Not in free functions: a template does not find them for a type of another namespace. Nothing is chosen for each element.
- **Thousands of elements**: one array for each kind, each with its own loop, and a structure to cull them.

## The newest C++

- Where the newest standard says something more directly, write it the new way, also in the code you are already changing: explicit object parameters instead of a const and a non-const overload, move-only functions, `std::expected`, monadic optionals, enumerate and zip views, `ranges::to`, flat maps for small or read-only maps, a deleted function with its reason.
- A switch over all the enumerators has no default, so that a new one is a warning.
- **Before ruling out a feature, check whether a newer release of the compiler has it.** Static reflection was once ruled out because of the compiler of the day, when the next release already had it: the user was right to be surprised.
- Arrived with GCC 16.2 (tried on 2026-12-16): static reflection with annotations, optional references, `function_ref`, `inplace_vector`, `mdspan`. Use them where they say something more directly.
- Not in the compiler yet (same check): `hive`, `import std`. Contracts compile, but the program must define what a violation does, which was not decided: assertions until then. The print functions need one more library to link: what is printed goes through the log. Do not add a library to have any of these, and try again when the compiler changes.
- **A component is described once, in its own declaration.** The compiler reads the names, the public fields and the enums, and what the editor must know of a field is an annotation beside it. From that the runtime descriptions of the ECS library are filled when the program starts, and every operation (showing, saving, loading) is written once over them. The alternatives were virtual functions on the components, which list the fields again for each operation, and a registration by hand, which repeated each name and could attach a text to the wrong field without a word.
- The annotations are written through macros, because the static analysis cannot read them yet and would stop at the first one. What reads the types with the reflection is behind the feature test of the language, for the same reason. The macros go when the analysis can read the annotations: propose it then.
- Before using a feature that is new to the project, compile three lines with it.
- Not worth it here even if they compile: coroutines and generators (they allocate and hide the order of a frame), assumptions given to the optimizer without a measurement.

## Headers and files

- **Include what you need.** A file includes the header of every type it names, also when it names it only through a pointer or a reference, and does not count on what another header happens to include. A source file may count on its own header. This holds even when the include is heavy, as the graphics headers: known, and accepted.
- **A forward declaration needs a reason**: the include would make a cycle, or the type is private and defined only in the source file. When a private struct is read by one source file only, declare it in the class and define it there.
- Order of the includes: own header, project, libraries, standard library.
- No function has its body in a header, not even a getter: the header is read to know what a thing does. Only templates and `constexpr` functions stay there, after the class. The release build has link-time optimization, which inlines them again; what that gives was not measured.
- Regions group the public functions only in a class that is large. A class that needs them to be read is usually two classes: check that first. The regions that small classes already have go when the class is changed.
- The source file defines the functions in the order in which the header declares them.
- **What only the source file uses is not in the header.** A function that does not touch the object is in the unnamed namespace of the source file, never a private static member: who reads the header would read something that is not about the object. The types that only such functions use go there too. A type that the members need as well stands beside the class, with a name of its own, because a free function cannot name a private one. A function that makes an object calls a public constructor of it, instead of writing its members. A test looks for private static functions.
- Named namespaces are short and under the one of the engine; the older ones are not renamed for this alone.
- No `using namespace` in a header. Macros only for what the language cannot do.
- Formatting comes from the configuration file at the root: do not format by hand against it, and do not reformat what you are not changing.

## Names and comments

- Types, functions, public fields, enumerators and constants are PascalCase; locals and parameters camelCase; private members and private functions camelCase with a leading underscore. The Core Guidelines prefer another style: being consistent counts more.
- **What already has a name is called by that name**: the one of the libraries and of the file formats we use, or of the papers and the books on the subject. Look it up before naming a type, a function or a value that others have met too. With a word made up here, who knows the subject looks for a difference that is not there, and who does not know it cannot look it up.
- A word of our own is only for what is ours. When something close to it has a usual name, the comment says it.
- A known word is not used for another thing, and one word does not stand for two.
- **When what a thing holds changes, its name is read again**, with its comment and the names of its tests. One was left behind once: it named what had just been taken out of it, and a test with the same word went on passing without testing anything.
- A suffix says what a thing is: a system, a factory, a store, a tag, settings, utilities.
- A comment is one or two lines: what a thing is for, a unit, a precondition. Not what the next line does, not a name said again.
- A longer reason, and the papers behind a part, go in the document of that part: see "Documents".
- **Every public type and function of a header is documented with Doxygen**, in the one style that the user chose; fields and enumerators when their name does not say it all. The private part, the source files and the shaders keep plain comments.

      /**
       * \brief Tells what the thing does, in one sentence that begins with a verb: a second line begins with one more
       *  space.
       * \param name What is given, with its unit, its space, and what is asked of it.
       * \return What comes back, and what null means.
       */

  Only these tags, and the one for a template parameter; every parameter and every result has its own; one or two lines each, 120 columns. It says what the thing does, what it asks, and what it costs who calls it. **Never how it works**, who calls it, what was there before, a measurement or a paper: that is in the bodies or in the docs folder. Overrides, copies, moves and what is deleted have none. Tests check the format.

## Documents

- **The docs folder explains the project to somebody who sees it for the first time**: what each big part does, how the parts work together, how to use them, their limits. One page for each part, that is read in some minutes. The readme says what the project is, how to build it, and which page to read for what.
- **It describes the code as it is, not how it came to be.** No experiments, tables of measurements, dates, attempts that were discarded, plans to study by, or pages about one scene: the pages had become a diary of the work, and nobody could find in them what a part does. The history of git has all that.
- A decision that came from a measurement is told by what follows from it, as a limit or as what to measure again, and not by its numbers.
- What a class or a function does is in its header, and is not said again. A page names the main ones, so that they can be searched for.
- Explaining how something works and telling how to do something are kept apart, each under its own title.
- A page changes in the same commit as what it describes. A test checks that the pages and the sections that the code names are there.

## Values, const and types

- Braces for every initialization: they refuse narrowing. Every member has a default value.
- `const` unless it changes; `constexpr` with a name for what is known when compiling. A constant that more than one file uses is in a header of its own, not a member of a class.
- `mutable` only for a cache or a buffer made at the first use.
- Fixed-size integers for what is stored many times or goes to the GPU. The size type of the library for sizes of containers. The type of a library is converted at the border with it.
- Scoped enums only. Conversions that may lose something are written with `static_cast`. No C casts, no `const_cast`; `reinterpret_cast` only at the border with a C library. Signed and unsigned are not mixed.
- Computed floats are not compared exactly, nor with an epsilon made up on the spot: there is one set of functions with one tolerance, relative above 1. The exact comparison stays where it is right: a value that was assigned and never computed, a choice where both answers are good at the threshold, a guard against dividing by zero, a test that must not accept more than what is true.
- "Nothing" is a null pointer, a null entity, a default handle, or an empty optional.
- No C arrays, but for the texts of an annotation: its value must be usable as a template argument, which a pointer to a literal is not, and a literal initializes only a plain array of characters.

## Functions

- One operation, a name that says it, short enough to be read at once.
- What is 16 bytes or less is passed by value, the rest by reference to const. A sequence is a span, a text that is only read is a string view, a path is a path and never its string (which loses characters on Windows). What the function keeps is taken by value and moved.
- A reference is always there; a pointer may be null. Neither owns.
- Results are returned, several as a struct with names. An output parameter only for a buffer that is reused at every frame. A function that changes the elements of an array but not their number takes a span.
- `nodiscard` on what is called for its value.
- A callable used during the call is a template parameter with a concept. One that is kept is a move-only function, and only at the border of the application, never in systems or components, where it would be a hidden call.
- A lambda is a few lines. A longer or recursive step is a function with a name.
- A lambda that outlives the call captures by value what it names.
- Range algorithms when their name says what the loop does; a plain loop when it is clearer, or hot and measured.

## Classes and ownership

- A struct for fields that vary on their own; a class when there is something to keep true.
- **A class has one job and few members.** When some of its members change together and by nothing else, they are a class of their own: a part, held by value, that knows neither the other parts nor who holds it. The holder calls the parts in order. Signs that it is time: a function that must be read with five members in mind, a dozen members, comments that say which members go together.
- Keep what decides apart from what calls the GPU, so that it can be tested without one.
- What is written twice becomes a function in a file of utilities.
- A class declares no public types inside it: they stand beside it, with a name of their own.
- Rule of zero first. A class that owns something the compiler does not know declares all five: movable without throwing if it lives in a container, neither copyable nor movable otherwise.
- One-argument constructors and conversions are explicit. A constructor leaves the object ready or throws: a separate initialization only when it needs something that does not exist yet.
- Ownership, from the first that is enough: a value; an element of a container referred to by index or handle; a `unique_ptr` when the address must not change. No `new`, `delete`, `malloc`.
- When the order of destruction matters, the members are declared in that order and a comment says so.

## Data that scales

- Many things of a kind are rows of contiguous arrays, referred to by index: not objects allocated one by one. One array for each field when the loops read different fields, one array of structs when they are always read together.
- Nothing is allocated for each element in each frame: scratch memory is kept from frame to frame.
- The hash map is the flat one of the library we already have, not the one of the standard.
- No optimization, and no claim about speed, without a number.

## Errors

| What happened | Do |
|---|---|
| The caller broke the contract | An assertion |
| The application cannot start | Throw; nobody catches it but the entry point, which logs it |
| Something outside the program failed while running (a file, an import) | Return an expected with the reason, a sentence for a person. The caller decides, logs it once and goes on |
| Something odd that has a fallback | A warning in the log, and the fallback |
| It may simply not be there | An optional, a null pointer, a null handle |

- Nothing throws during the frame: it would leave the world halfway through a step.
- Who returns an error does not log it too.
- Destructors do not throw, also when they wait for the GPU.

## Threads

- Parallel loops go through the pool of the engine: no thread is started for a piece of work.
- Locks have a scope and a name, waits have a condition, and unknown code is not called while a lock is held. The mutex is declared next to what it protects.
- Atomics only for a counter or a flag. No lock-free structures. Threads join by themselves.
- One exception, inside the pool: the running job is given to the threads through an atomic pointer, with a counter of who may be reading it. Entering and leaving a loop through a mutex took up to three times as long, and a step has more than a hundred short loops. It stays because it was measured, is in one place, and is a few lines that can be reasoned about at once. A second one needs the same reasons: ask first.

## Reviewing with this skill

1. Search first, then read: casts, mutable statics, `new` and shared ownership, classes with a destructor and not the other four, one-argument constructors that are not explicit, erased callables, templates without a concept, forward declarations.
2. A search result is a place to look, not a finding: verify it in the code.
3. The static analysis at the root had no warning when it was last run (2026-12-21). A new one is fixed, or silenced with the reason beside it.
4. Do not report what the tests on the sources already check, public fields of data, or missing smart pointers where there is a handle.
5. A rule that can be checked by reading the sources deserves a test.
6. Use the format of the report of the ECS review skill.
