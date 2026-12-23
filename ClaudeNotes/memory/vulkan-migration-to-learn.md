---
name: vulkan-migration-to-learn
description: "The user plans to move Vishengine from OpenGL 4.6 to Vulkan together with me, also to learn Vulkan; plan agreed 2026-12-10"
metadata:
  node_type: memory
  type: project
  originSessionId: 1b201df6-57f7-4d36-9271-52497506dd6a
  modified: 2026-12-10T17:33:42.955Z
---

On 2026-12-10 the user agreed to a plan to port Vishengine from OpenGL 4.6 to Vulkan 1.3. The steps: Phase 0 prep in GL on master (GL types only in Platform/, depth 0..1, uniforms into push-constant-sized structs, Vulkan-compatible GLSL checked by glslang, GPU readbacks behind one function). Then a `vulkan` branch: core, resources, pipelines, passes, GPU physics, editor, tests, remove GL. Gains (async compute and the rest) only after it does everything OpenGL does now. Proposed libraries: VMA and volk, push descriptors.

**Why:** the user also wants to become skilled at Vulkan, so the migration is a study path done together, not just a port.

**How to apply:** the user wants me to be the teacher, in sessions done together: I explain each concept myself, starting from the engine's current GL code, rather than sending them off to read. Known sources (vkguide, Vulkan-Samples, Khronos sync examples, VMA docs) are what my explanations rest on and are named, not homework. Let the user write the core pieces when they want to. Follow [[read-the-literature-before-inventing]], [[no-build-or-tests-unless-asked]], [[fix-what-was-named]].
