---
name: cpp-modern-ecs
description: Use it whenever you write, review or refactor C++ in Vishengine, also when the request does not mention style, for a new class, a function signature, ownership, const, casts, templates, errors, threads, or which C++23/26 feature to use. It is the C++ Core Guidelines for C++26, without what fights a data-oriented ECS (no gameplay hierarchies, no shared_ptr, no getters on data), in the conventions the code already has. It replaces generic C++ skills such as cpp-coding-standards in this project.
---

# Modern C++ for a data-oriented ECS

The goal is the same as in `entt-ecs-architecture`: simple, correct and fast code. This skill is about the C++ itself: what a function takes and returns, who owns what, what is `const`, how an error is reported.

It is the [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines) (ids in parentheses), minus the parts written for object-oriented code. Standard: **C++26**, the newest (`cxx_std_26` in `CMakeLists.txt`), with `/W4` or `-Wall -Wextra -Wpedantic`. The compiler is GCC 15 (MinGW), which does not have all of it yet: see "C++23 and C++26".

This skill is kept up to date with what is decided while working on the project: when a discussion changes a rule, change it here too. If a rule costs more than it gives in a specific case, say so before applying it.

## Who wins

| Where | What applies |
|---|---|
| `Components/`, `Resources/`, and the ones of the editor | The ECS skills win: aggregates of data. From here only "Initialization and const", "Types" and "Naming". |
| `Systems/`, and the ones of the editor | The ECS skills decide the shape (free function, contract, no state shared with other systems). This skill decides the body. |
| Everything else: `AssetStores/`, `Core/`, `DataStructures/`, `Physics/`, `Platform/`, `RenderingComponents/`, `Shaders/`, panels | This skill, all of it. |
| `Tests/` | The same, relaxed where a library asks for it (GoogleTest macros, an Assimp buffer made with `new` because Assimp deletes it). |
| `Libs/` | Not ours: never reviewed, never changed. |

A generic C++ skill, or the Core Guidelines themselves, lose against this file; this file loses against the ECS skills in the first two rows.

## What we do not take from the Core Guidelines

Each of these is a good rule somewhere else. Here it would bring back the design that the ECS replaces.

- **Class hierarchies** (C.120 and following). What varies among the things of the scene is which components they have, not which class they are. The only interface is `IPanel`, because the editor keeps a list of panels that it only draws. Ask before adding a second one. Where there is one: public virtual destructor, `override` alone on the overriders, `final` on the leaves (C.35, C.128).
  Where an interface seems to help, the choice depends on what varies:
  - **Things of a closed set of kinds in one list** (the shapes of the colliders): a `std::variant` of one struct for each kind, each with only its own fields (`SolidShape` in `Solid`), what they all have outside it (`Solid::Position`, `Rotation`), and `std::visit` over a function overloaded for each kind (`FindSurfaceDistance`). Not an `enum class` kind with the fields of every kind in one struct: nothing stops a sphere from having the sides of a box, and a kind left out of a `switch` is only a warning, of a `visit` an error. It costs what the `switch` would: each element is as large as its largest kind plus an index, and `visit` jumps once for each. For the GPU it becomes the kind as a number (`index()`, checked by a `static_assert` against the shader) and the fields of that kind (`GpuColliders::_packSizes`). Where one call needs a different function for each kind and something of its own, `Overloaded{...}` with one short lambda for each kind.
  - **The same code for different types** (`MovingPlanes` and `MovingSolids` are `KinematicColliders<Plane>` and `<Solid>`): a template constrained by a concept (`KinematicShape`), with what changes from a type to another in a specialization of a traits template next to the type (`VE::Kinematic::Traits<Plane>`, as `std::hash`). Not in free functions: in the global namespace they pollute it, and in a namespace of their own the template does not find them for a type that is not in it (argument-dependent lookup looks only in the namespace of the type). Each type keeps its own contiguous array, and nothing is chosen for each element.
  - **Thousands of them**: one array for each kind, each with its own loop, and a structure to cull them (see the memory of the colliders). Only there the variant loses: one loop for each kind jumps nowhere, can be vectorized, and on the GPU the threads of a warp do the same work.
- **`shared_ptr`** (R.20). There is none. What several things share is an asset: a `Handle<T>` to a store that counts the references. A handle is 8 bytes, can be copied with `memcpy`, goes to the GPU, and recognizes a removed asset instead of keeping it alive.
- **Getters and setters on data** (C.9). Components, resources and settings are `struct`s with public fields. A getter in front of a field that anybody may set protects nothing.
- **"Wrap it in a class"**. Behavior without state is a free function in a namespace (`TransformUtils`, `LightFactory`, a system).
- **`const` data members** (Con.4). They take away assignment and moving (C.12), and EnTT moves the components when it packs a storage. Make the object `const`, not its fields. The exception is a scoped guard that is never moved (`Log::EntriesView`).
- **Exceptions as the way to report every failure, and hierarchies of exception types** (E.2, E.14). A failure that the program goes on from is a `std::expected`. See "Errors".
- **`snake_case` and a trailing `_`** (NL.10). The project has its own style, and NL.8 (be consistent) is the rule that counts.
- **Strong types for every unit** (I.4, `struct Temperature { double kelvin; }`). The unit is in the name instead: `DeltaSeconds`, `FixedStepSeconds`, `RemainingSeconds`. glm does the maths, and wrappers would be unwrapped at every line.

## C++23 and C++26

The newest standard is there to be used: where it says something more directly, write it the new way, also in the code you are already changing.

| Instead of | Write |
|---|---|
| `static_cast<std::size_t>(layer)` on an enum | `std::to_underlying(layer)` |
| a const and a non-const overload, one written with `const_cast` | one function with an explicit object: `template<typename Self> [[nodiscard]] auto* Get(this Self& self, HandleType handle)` |
| `std::function` for a callable that is kept | `std::move_only_function<void()>`: what it captures does not have to be copyable |
| a `bool` or an empty result, when the caller needs to know why it failed | `std::expected<T, std::string>` (see "Errors") |
| `if (value) { use(*value); } else { fallback; }` | `value.transform(use).value_or(fallback)`, also `and_then` and `or_else`, when it reads better |
| a counter kept next to a range `for`, or two indices walking two containers | `std::views::enumerate(range)`, `std::views::zip(a, b)` |
| a loop of `push_back` to fill a container from a range | `range | std::views::transform(f) | std::ranges::to<std::vector>()` |
| `std::ranges::find(range, x) != range.end()` | `std::ranges::contains(range, x)` |
| `std::map` or `std::set` that is small, or filled once and then only read | `std::flat_map`, `std::flat_set`: contiguous, sorted |
| a `default:` that only exists to silence a `switch` over all the enumerators | no `default`, and `std::unreachable()` after the `switch`: a new enumerator is then a warning there |
| a name made up for a binding that is not used | `_`: `for (const auto [entity, _] : view.each())` |
| `std::size_t index{0}` | `auto index{0uz}` |
| `= delete;` with a comment that says why | `= delete("owns images of the GPU");`, when the reason helps who gets the error |

**Not in our compiler yet** (checked by compiling with GCC 15.2 on 2026-12-02). Do not write them, and do not work around them with a library:

| Missing | Until then |
|---|---|
| contracts: `pre`, `post`, `contract_assert` | `assert` |
| `std::optional<T&>` | a pointer that may be null |
| `std::function_ref` | a template parameter for the callable |
| `std::inplace_vector`, `std::hive`, `std::mdspan` | `std::array` with a count, `std::vector`, an index computed by hand |
| reflection: `^^T`, `<meta>` | the fields are listed by hand, e.g. in the inspector |
| `import std;` | `#include` |
| `std::print`, `std::stacktrace`: they compile, but on MinGW they need one more library to link | `Log`, which formats with `std::format` |

Before using anything of C++23 or C++26 that is in neither table, compile three lines that use it with the compiler of the project: a feature of the standard that the library does not have yet fails only there. When the compiler is updated, check the second table again and move what has arrived.

C++26 also takes things away. Found when the project moved to it: arrays are no longer compared, and a string literal is an array, so `std::ranges::find(entries, "name", &Entry::Name)` does not compile. Pass a `std::string_view{"name"}`.

Not worth it here, even if they compile: coroutines and `std::generator` (they allocate, and hide the order of a frame), `[[assume]]` without a measurement, `#embed` (shaders are read from files).

## Naming and files

- `PascalCase`: types, functions, namespaces, public fields, enumerators, constants. `camelCase`: parameters and locals. `_camelCase`: private members **and** private methods. No Hungarian notation (NL.5), no `ALL_CAPS` outside macros (NL.9).
- Suffixes that say what a thing is: `...System`, `...Factory`, `...Utils`, `...Store`, `...Tag`, `...Settings`.
- `#pragma once`. Include what you need: a file includes the header of every type that it names, also when it names it only through a pointer or a reference, and does not count on what another header happens to include (a `.cpp` counts on its own header). So a header compiles alone (SF.11). A forward declaration is not a way to save an include. It needs one of these reasons:
  - the include would make a cycle: `GpuDevice` owns the `GpuCommands` that hold a reference to it;
  - the type is private and defined in the `.cpp` that alone reads it: a pimpl, `struct Anchor;` in `PhysicsSystem`.
- Includes: the own header, then the project, then the libraries, then the standard library.
- No function is implemented in a header, not even a one-line getter: the header declares, the `.cpp` defines (a header without one gets it, in the same folder). Only what the compiler must see stays in the header: templates and `constexpr` functions, whose bodies go after the class, not inside it. `= default` and `= delete` are not bodies. Release links with LTO (`INTERPROCEDURAL_OPTIMIZATION_RELEASE` in `CMakeLists.txt`), which inlines across files what the headers no longer do.
- The public functions are in `#pragma region` groups: getters, setters, and whatever else divides them (simulation, queries, colliders...). Not for the constructors and the destructor, not for a single function, and not for the private functions, unless a class has so many (a dozen or more: `PhysicsSystem`, `Octree`) that they need dividing. A blank line after `#pragma region` and before `#pragma endregion`, and one between any two functions. The `.cpp` defines them in the same regions and the same order as the header declares them, so that one is read beside the other. The comment that says what a function is for stays on the declaration; the one that says how it works goes with the body.
- A named namespace is `VE::` (VishEngine) and a very short name of what it holds: `VE::Particle` for the constants of the particles (`Physics/Particles/ParticleConstants.h`). The namespaces written before this rule (`Math`, `CoordUtils`, `TransformUtils`, the systems and factories...) are not renamed yet.
- Helpers of a single `.cpp` go in an unnamed namespace, not `static`.
- `using namespace` never in a header, and in a `.cpp` only inside the function that needs it (`std::chrono_literals`) (SF.7).
- A specialization of a variable template in a header is `inline constexpr`: `constexpr` alone gives a definition to each file, and the linker refuses them (`VE::IsFlags`, `Platform/EnumFlags.h`).
- Macros only for what the language cannot do: `PROFILE_SCOPE` needs `__LINE__`. A constant is `constexpr`, a variant is an `enum class` (Enum.1).
- The format is `.clang-format`: 4 spaces, no tabs. Do not format by hand against it.
- Comments are short: what a thing is for, a unit, a precondition, in one or two lines. Not what the next line does, and not a getter whose name says it. A class gets a line or two, not a page. `CodeStyle.ACommentIsOneOrTwoLines` checks it in the folders below.
- What a header says to who uses it is Doxygen: `/// @brief` in a line or two, then only the tags that add something: `@param` (a unit, an owner that must outlive, not every parameter), `@pre` (what the caller must have done), `@return` (when null or empty, until when it is valid), `@note` (`Waits for the GPU.`), `@see`. It says what a thing does and what it asks, never how it does it: the mechanism goes with the body or in `Docs/<Subject>.md`. It does not name who calls it, nor what was there before (OpenGL). A name that says everything has no comment. Private members, and the code of a `.cpp`, keep `//`.
  `CodeStyle.ThePublicPartOfAHeaderIsDocumentedWithDoxygen` checks it in `Platform/`, `RenderingComponents/` and `Physics/Gpu/`. The headers of the other folders are turned to it when they are rewritten, and their folder is then added to the test.
- The long reasons, the measurements, the alternatives tried and the references to papers go in `Docs/<Subject>.md` (the physics: `Docs/Physics.md`), and the code points there with "See Docs/Physics.md." When a change is measured, the number goes in the doc, not in the comment.

## Initialization and const

- Braces everywhere (ES.23): `const auto size{view.size()};`, `uint32_t index{};`. They refuse narrowing conversions.
- Every member has a default initializer, also `{}` (ES.20, C.48): an aggregate is never half initialized, and `T{}` is always a valid value. The one exception: a container of a private struct defined in the `.cpp` (see "Classes and ownership").
- `const` unless it changes (ES.25, Con.1): locals, by-value parameters in the definition (not in the declaration, where it means nothing), `const auto* const` for a pointer that neither moves nor writes.
- Member functions are `const` unless they change the object (Con.2). `mutable` only for a cache, or a buffer made at the first use, that does not change what the object means (`LineDrawer::_vertexBuffer`).
- What is known at compile time is `constexpr`, with a name (Con.5, ES.45): in the unnamed namespace of the `.cpp` when only that file uses it; when more files do (the other solver, a shader that is given it, a system, the tests), in a header of its own under a namespace (`VE::Particle` in `Physics/Particles/ParticleConstants.h`), not as `static constexpr` members of a class: they are not its interface and only fill it. A value that the class gives back goes there too (`VE::Constraint::NoColor` in `ConstraintConstants.h`, not `ColoredConstraints::NoColor`). So does a limit of its own that its tests check (`VE::Collider::BvhLeafSize`, `VE::Frame::MaxStepsPerFrame`): no public constant is a member of a class. A `static constexpr` stays in a class only when it is private and the inline code of its header needs it (`SpatialHash::MaxCellsPerAxis`). A number in the middle of the code needs a name or a comment; 0, 1 and what the line itself explains do not.
- A value that needs a few statements to compute, and never changes afterwards, comes from a lambda called on the spot (ES.28).
- Aggregates with several fields are built with designated initializers: `Job{.Invoke = ..., .Count = count}`.

## Types

- Fixed sizes for what is stored many times or goes to the GPU: `uint32_t` indices, `enum class X : uint8_t`. `std::size_t` for the sizes of containers (its literal is `0uz`). `int` where a library speaks `int` (GLFW keys, ImGui), converted at the border.
- `enum class`, never a plain `enum` (Enum.3). Its number is `std::to_underlying(value)`.
- Conversions that may lose something are written, with `static_cast` (ES.46). No C casts, no `float(x)` (ES.48).
- `reinterpret_cast` only at the border with a C library: the handle of a Vulkan descriptor set as an ImGui texture id, the bytes of a file. No `const_cast` (ES.50): the const and the non-const version of a function are one function with an explicit object (`this Self& self`). The only one left is where a C library hands back a `const void*` that was ours.
- Do not mix signed and unsigned in arithmetic and comparisons (ES.100). A warning is fixed, not silenced.
- Floats that were computed are not compared with `==`, `<=`, `>=`, nor with an epsilon written in the middle of the code: `Math::IsNearlyEqual`, `IsNearlyZero`, `IsGreaterOrEqual`, `IsLesserOrEqual` (`Math/Math.h`). `Math::Tolerance` is 1e-5, absolute up to 1 and relative above, because the distance between two consecutive floats grows with them; pass another one only with a comment that says why (`IsSameRotation`). The exact comparison stays where it is the right one:
  - a value that is assigned and never computed: a 0 that means "no limit", an input that did not move, a color to batch by;
  - a choice where both answers are good at the threshold: the sign of a normal in `Frustum`, the closest of two hits;
  - a test that only keeps a division by zero out, when what comes out of a tiny divisor is still good (clamped, or multiplied back by something as small): `lengthSquared == 0.f`, `denominator > 0.f`, as in `Math::FindDistanceBetweenSegments` and `Math::FindDistanceToSegment` (`Math/Geometry.h`, where the geometry that more than one place needs goes). A made-up epsilon there ("shorter than a micrometer is a point") is a unit of measure that nobody chose, and `IsNearlyZero` is not the answer either: its tolerance is for numbers around 1, not for squared lengths;
  - a test that must not accept more than what is true: an entry fits in a cell of the octree only if it really does, or it sticks out of the loose bounds and is culled while visible.
- "Nothing": `nullptr` for a pointer (ES.47), `entt::null` for an entity, `Handle<T>{}` for an asset, `std::optional<T>` for a value.
- No C arrays: `std::array` when the size is known, `std::vector` otherwise (SL.con.1).
- Only `Platform/Gpu/` speaks Vulkan. Above it the GPU is asked with the types of the engine (`GpuFormat`, `GpuSampler`, `TextureFilter`, `GpuVertexFormat`, a `glm::vec4` to clear to): no `Vk` name, no `<vulkan/...>` include. `Platform/Gpu/VulkanTypes.h` turns them into the ones of Vulkan. The border is the files of the editor that feed the backend of ImGui (`ImGuiVulkanBackend`, `ImageTextures`, `GUIDrawer`). `Architecture.OnlyThePlatformSpeaksVulkan` checks it.
- A handle of Vulkan has an owner that destroys it, not a class with a destructor written for it: `VE::Vulkan::Unique<VkPipeline>` (`VulkanHandles.h`), `AllocatedBuffer` and `AllocatedImage` (`VulkanMemory.h`). What commands that are recorded may still use is moved into `GpuDevice::KeepUntilDone()`. Before writing a create call, a list to fill, a barrier or a conversion by hand, look in `VulkanCalls.h`, `VulkanBarriers.h` and `VulkanTypes.h`.
- A handle of Vulkan can come back after its object is destroyed: what is kept for an object of the GPU is kept by a number that does not (`GpuImage::GetId()`), not by its handle or its address.
- `const` on a `GpuBuffer` or a `GpuImage` is about its storage (the handle, the size), not about what it holds: a system writes a buffer and draws on an image from a `const` function, through `GpuCommands`.

## Functions

- One operation, a name that says it, short enough to be read at once (F.1-F.3).
- Parameters (F.16):
  - by value what is cheap to copy, that is 16 bytes or less: numbers, enums, `entt::entity`, `Handle<T>`, `glm::vec2`/`vec3`/`vec4`, `glm::quat`, `ImVec2`/`ImVec4`, `std::span`, `std::string_view`. A reference to them is an indirection, and the compiler must assume that it aliases what the function writes;
  - `const&` the rest: `glm::mat4`, `Transform`, `Box`, `Ray`, containers, strings;
  - `std::span<const T>` for a contiguous sequence, not `const std::vector<T>&`: the caller may have an array, a part of a vector, a storage;
  - `std::string_view` for text that is only read, also when it is looked up in a map of strings: give the map a transparent hash (`is_transparent`), so that a literal does not become a `std::string` at every call. `const std::string&` only if the function needs the final zero for a C library (`Window`);
  - `std::filesystem::path` for a path (`GpuPipeline`, `Texture::FromFile`), never its `.string()`, which loses what is not in the code page on Windows. It is turned into text with `Paths::ToUtf8` only to show it;
  - by value, then `std::move`, what the function keeps (`explicit Framebuffer(FramebufferSpec spec)`, `SlotMap::Add(T value)`).
- Reference: it is always there. Pointer: it may be missing (`ThreadPool* threadPool = nullptr`, what `ctx().find` returns). A raw pointer or a reference never owns (R.3, I.11).
- Results are returned (F.20): a value, a `struct` with names for several values (`RaycastHit`, F.21), a `std::optional` when there may be none, a `std::expected` when it may fail. One exception: a buffer that the caller reuses from frame to frame so that nothing is allocated, as an output parameter, with a comment saying so.
- Output and in-out parameters are not the same (F.20, F.17). An output, what the function makes, is returned. An in-out, what the caller has and the function changes, is a `T&`. And when the function changes the elements of an array but never how many they are, it takes a `std::span<T>` and not the container: the signature then says what is written (`std::span<glm::vec3>`) and what is only read (`std::span<const float>`). Several spans of the same rows go in a struct of spans, a view passed by value like a span (`ContactParticles` of `ContactSolver::Solve`).
- `[[nodiscard]]` on what returns a value that is the reason for the call: queries, getters, allocations, "was it the last one".
- A callable that is used during the call is a template parameter (`ForEach(const Visit& visit)`, `ParallelFor`): no allocation, inlined. A callable that is kept for later is a `std::move_only_function`, and only at the border of the application (`Window::SetRefreshCallback`): never in systems and components, where a kept callable is a hidden call. `std::function` only if the callable must be copied.
- A new template says what it needs with a concept (T.10, T.11): `std::invocable<entt::entity> auto`, `std::ranges::range`, `std::integral`. The error then appears at the call, not inside the body. For a callable that is taken as `const Callable&`, constrain what is actually called: `requires std::invocable<const Callable&, std::size_t, std::size_t>` (`ThreadPool::ParallelFor`, `SlotMap::ForEach`, `RenderPasses::ForEach`).
- A lambda is short: a few lines, read where it is written (a comparison, the body of a `view.each`). A longer step, or a recursive one, is a function with a name, in the unnamed namespace of the `.cpp` (a private member only if it needs the members): a big lambda inside a function makes that function long and hard to read (`BuildNodes` of `TriangleBvh.cpp`, which was a recursive lambda in the constructor). Never `this auto& self` to make a lambda recursive.
- A lambda that does not outlive the call may capture with `[&]` (`view.each`, `ParallelFor`). One that is kept, or goes to another thread and is not waited for, captures by value what it names (F.53).
- `noexcept` on move constructors, move assignments and `swap`: a `std::vector` copies instead of moving without it. Not sprinkled elsewhere.
- Loops: an algorithm or a view of `std::ranges` when its name says what the loop does (`find_if`, `all_of`, `contains`, `sort`, `views::enumerate`, `views::zip`); a plain loop when it is clearer, or hot and measured. A chain of views that needs a comment to be understood was clearer as a loop.

## Classes and ownership

- `struct`: fields that vary independently, all public, no constructors (C.2). `class`: there is an invariant to keep, so the members are private (C.9).
- A class declares no public types: a struct that its functions take or give back (`SurfacePoint`, `BvhNode`, `ClothToWrite`) is declared beside it in the header, at namespace scope, with a name that stands on its own. Not nested: the header reads as the types, then the class, and the callers do not write `TriangleBvh::Closest`. The exceptions are the traits that a template reads by name (`Traits<Plane>::Motion`) and the types inside a `struct` of data (`DebugLines::Line`).
- A private struct that only the `.cpp` reads is declared in the class (`struct Row;`) and defined in the `.cpp` (`struct HierarchyPanel::Row {...};`), so the header shows only what the class is. Its constructor and destructor must then be defined in the `.cpp`, where the struct is complete: a class without them (rule of zero) keeps its private structs in the header rather than declare them only for this. A private struct that is a member by value, or that the header itself uses (a template, an inline function), stays in the header. A `static_assert` on its size goes in a member function, the constructor: outside the class its name is private. The members that hold it are written without `{}` (`std::vector<Row> _rows;`, still empty): with it GCC 15 builds the vector where the header is read, and needs the struct complete there.
- No class is a `friend` of another, to call its private functions (`CodeStyle.NoClassIsAFriendOfAnother`). When that seems needed, something is in the wrong place: give the thing to one owner (the device begins, ends and recycles the command buffer: the recorder had to be told to end it), or make what is asked a public function that means something to anyone and is safe to call (`GpuCommands::Unbind`, which a buffer calls when it dies), or let a part read what is public instead of being told (the staging memory reads the serials). Not an abstract class with one implementation, and not a public function "that only this class may call". See "No class is a friend of another" in `Docs/Vulkan.md`.
- A class has one job, and few members. When some of its members are changed together and by nothing else, they are a class of their own (`GpuRenderTarget`, `GpuBufferHazards` in `GpuCommands`; `SceneInstances` in `GpuScene`): a part, held by value, that does not know the other parts nor who holds it. The one that holds them calls them in order, and its public functions do not change. The part that decides something is kept apart from the one that calls the GPU, so that it has a test without a GPU (`GpuRetirementQueue`, `SceneDrawables`, `CollidingObjects`, `GpuParticleMirror`). A sign that it is time: a function that has to be read with five members in mind, a dozen members, comments that say which members go together.
- Rule of zero first (C.20): members that manage themselves, nothing declared.
- A class that owns something the compiler does not know (a handle of the GPU, a thread) declares all five (C.21), so that nobody has to remember which ones the compiler takes away:
  - it stays where it is made: destructor, and the four others `= delete` (`GpuTimer`, `GUIDrawer`);
  - it lives in a container: move operations with `std::exchange` and `noexcept`, copies deleted (`GpuBuffer`, `AssetHolder`).
  A default copy of a class with a handle of the GPU destroys the object twice.
- Constructors with one argument, and conversion operators, are `explicit` (C.46): `explicit operator bool`.
- A constructor leaves the object ready, or throws (C.41). A separate `Init()` only when it needs something that does not exist yet when the object is built, e.g. the registry for the signals of a system. A constructor that only stores its arguments, followed by an `Initialize()` that does the work, forces the owner to hold the object through a pointer.
- Ownership, from the first that is enough (R.5, R.21):
  1. a member, or a local, by value;
  2. an element of a container or of a store, referred to with an index or a `Handle<T>`;
  3. `std::unique_ptr`, with `std::make_unique`, when the object must keep its address while its owner moves it around, or is built later than its owner (the framebuffers in their store). An order of construction and destruction is not a reason: members are built in the order they are declared, as in `Engine`.
  No `new`, `delete`, `malloc` (R.10, R.11). No `unique_ptr` in components and resources: a test forbids it.
- Members are destroyed in the reverse order of their declaration. When that order matters (the stores after what refers to them, the window and the device before everything that uses the GPU), say it in a comment next to the members.
- No global or `static` variables that change (I.2). The state of a system is its private members, the shared one is a resource. `Log` and `Profiler` are the two that exist for the whole process, for diagnostics; do not add a third without asking.

## Data that scales

The engine is for a huge number of simple things (Per.7, Per.19): the layout of the data decides the speed more than the code does.

- Many things of a kind are rows of contiguous arrays, referred to with `uint32_t` indices. Not objects allocated one by one, not `std::vector<std::unique_ptr<T>>`.
- One array for each field when the loops read different fields (`ParticleSolver`: positions, velocities, inverse masses). One array of structs when the fields are always used together (`DistanceConstraint`).
- No allocation for each element in each frame: reserve, and keep the scratch vectors as members from frame to frame.
- Maps: `ankerl::unordered_dense` (already in `Libs/`) rather than `std::unordered_map`. When the order is used: `std::flat_map` if it is small or rarely changes, `std::map` if elements come and go all the time (`RangeAllocator`).
- Do not optimize, and do not claim a speed, without a number (Per.1, Per.6): see `entt-ecs-performance`.

## Errors

One strategy (E.1), chosen by what failed:

| What happened | Do | Example |
|---|---|---|
| The caller broke the contract: a bug | `assert` | `assert(referenceCount > 0)` |
| The application cannot start: no window, no GPU that can run it, no shader file | `throw std::runtime_error{"what, and which file"}`; nobody catches it, it ends the program | `Window.cpp`, `GpuDevice.cpp`, `GpuPipeline.cpp` |
| Something outside the program failed while running: a file of the user, an import | return `std::expected<T, std::string>` with the reason; the caller, who knows what the user was doing, logs it with `Log::Error` or shows it, and goes on | `Texture::FromFile`, logged by `TextureStore`. `ModelLoader` is older: it logs by itself and returns a `bool`. Change it when you touch it |
| Something odd that has a fallback | `Log::Warning`, and the fallback | the font of the editor, the default scene |
| It may simply not be there, and no reason is needed | `std::optional`, a null pointer, `entt::null`, a null handle | `Octree::Raycast`, `ctx().find` |

- A failure is logged once, by whoever decides what happens next. A function that returns a `std::expected` does not log too.
- The error of a `std::expected` is a sentence for a person, in a `std::string`. An `enum class` of errors only when the caller does different things for different errors.
- Nothing throws during the frame: systems, the solver and the loops neither throw nor catch. An exception there would leave the registry halfway through a step.
- Catch by `const&`, and only where something can be done about it (E.15, E.17). `catch (...)` only to carry an exception from a thread to the one that waits (`ThreadPool`).
- Destructors do not throw (E.16). No error codes in output parameters, no `errno`. A destructor that must wait for the GPU calls `GpuDevice::WaitIdle()`, which logs a failure, not `FlushAndWait()`, which throws it.

## Threads

- Parallel loops go through `ThreadPool::ParallelFor` (CP.4): do not start threads for a piece of work. What may run in parallel on the registry is in `entt-ecs-performance`.
- Locks are objects with a name: `const std::lock_guard lock{_mutex};` (CP.20, CP.44). Several mutexes together: `std::scoped_lock` (CP.21). `lock()`/`unlock()` by hand only on a `std::unique_lock` around a wait.
- Waiting always has a condition: `condition.wait(lock, [&] { return ...; })` (CP.42).
- The mutex is declared next to what it protects, and a comment says what that is. Do not call unknown code while holding it (CP.22).
- `std::atomic` for a counter or a flag, with a comment on who writes it. No lock-free structures (CP.100), no `volatile` (CP.8), no `detach()` (CP.26). A thread is a `std::jthread`, which joins by itself when its owner is destroyed.

## Reviewing with this skill

1. Search first, then read. Useful searches, from the root, on our folders only (not `Libs/`, not `cmake-build-*`):
   ```bash
   SRC="AssetStores Camera Components Coordinates Core DataStructures Editor Events Math Physics Platform RenderingComponents Resources Shaders Systems"
   G="grep -rnE --include=*.h --include=*.cpp"
   # casts to look at one by one
   $G 'reinterpret_cast|const_cast|\((float|double|int|unsigned|u?int[0-9]+_t|size_t|char|GL[A-Za-z]+) ?\*?\) ?[A-Za-z_(&*]' $SRC
   # state that changes, outside of objects
   $G '^\s*(static|thread_local|inline)\s+[^()]*[;={]' $SRC | grep -vE 'constexpr|\bconst\b'
   # ownership
   $G '\bnew\b|\bdelete\b[^;]|shared_ptr|malloc|free\(' $SRC | grep -vE '= delete|//'
   # classes with a destructor: do they declare all five?
   $G '~[A-Za-z]+\(\)' $SRC | grep '\.h:'
   # constructors with one argument that are not explicit
   $G '^\s+[A-Z][A-Za-z]+\((const )?[A-Za-z_:<>]+[&*]? [A-Za-z]+( = [^,)]+)?\);' $SRC | grep '\.h:' | grep -v explicit
   # callables kept or erased, templates without a concept, sequences passed as vectors
   $G 'std::function|template ?<typename|const std::vector<[^>]+>&' $SRC
   # what C++23 and C++26 say better: enums cast to numbers, sorted maps, threads joined by hand, find != end
   $G 'static_cast<(std::)?(size_t|u?int[0-9]*(_t)?)>\([a-z][A-Za-z]*\)|std::(map|set)<|std::thread [_a-z]|std::vector<std::thread>|\) != [A-Za-z_.>-]+end\(\)' $SRC
   # tabs, macros, using namespace
   $G $'^\t|#define|using namespace' $SRC
   ```
2. Run clang-tidy with the `.clang-tidy` of the root (CLion uses it too; `Tests/.clang-tidy` adds what differs for tests). The code has no warning: a new one is fixed, or silenced with a `NOLINT(check)` and a comment saying why.
3. Verify every result in the code before reporting it: a grep is a place to look, not a finding.
4. Do not report: `PascalCase` names, public fields of components and resources, a missing smart pointer where there is a handle, `struct`s without the five operations, what `ArchitectureTests` and `SystemContractTests` already check, anything in `Libs/`.
5. Report with the format of `entt-ecs-review`, most serious first, with these categories: `bug` (undefined behavior, a leak, a double delete, a data race), `ownership`, `types` (casts, narrowing, signedness), `const`, `interface` (parameters, results, `explicit`, `[[nodiscard]]`), `errors`, `style`. Say the rule (its id, or the section here) and the concrete fix.
6. A rule that can be checked by reading the sources deserves a test, as the ECS rules have: `Tests/Unit/ArchitectureTests.cpp` for who may know whom, `Tests/Unit/CodeStyleTests.cpp` for how the code is written.

## Checklist

- [ ] It is the simplest thing that works: a function before a class, a value before a pointer.
- [ ] No hierarchy, `shared_ptr`, getter on plain data, mutable global.
- [ ] Everything is initialized with braces; `const` and `constexpr` wherever nothing changes.
- [ ] Where C++23 or C++26 says it more directly, I wrote it that way, and what I used compiles with the compiler of the project.
- [ ] Conversions are `static_cast`s that I can justify; no C casts, no `const_cast`; signed and unsigned are not mixed.
- [ ] Parameters: cheap by value, the rest by `const&`, sequences as `std::span`, text as `std::string_view`. Results are returned, and `[[nodiscard]]`.
- [ ] A class that owns a resource declares all five; one-argument constructors are `explicit`.
- [ ] Nothing is allocated for each element in each frame.
- [ ] The failure is reported as the table says; nothing throws during the frame.
- [ ] Locks have a name, waits have a condition.
- [ ] It compiles without warnings, clang-tidy finds nothing, and `.clang-format` was applied.
