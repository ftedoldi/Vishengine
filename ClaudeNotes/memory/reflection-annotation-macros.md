---
name: reflection-annotation-macros
description: 2026-12-16 components carry editor info as C++26 annotations through VE_FIELD/VE_COMPONENT macros; drop the macros when Clang reads reflection
metadata:
  node_type: memory
  type: project
  originSessionId: 40b5c5bd-865c-49c6-88b6-8b3240401d0f
  modified: 2026-12-16T20:30:13.260Z
---

On 2026-12-16 the user chose to write the editor info of the components as C++26 annotations next to the fields (GCC 16.2,
-freflection), through the macros VE_FIELD, VE_COMPONENT, VE_FIELD_AS of Core/Reflection/Annotations.h, which are empty for
clang-tidy (LLVM 22 cannot parse `[[=`). The user: "quando esce la versione di clang verranno tolte".

**Why:** the registration by hand repeated every name and could attach an info to the wrong field; the alternative (infos
beside the registration with `.Field<^^T::X>`) was proposed and turned down.

**How to apply:** when upstream Clang (expected around 25) and CLion's clang-tidy read P2996 and P3394, propose replacing
the macros with the plain annotations and dropping the `__cpp_impl_reflection` guards in Reflection.h. GCC 16.2 lives in
C:\Users\franc\Tools\gcc-16.2.0\mingw64; the build I use is cmake-build-gcc16. See [[check-newer-compiler-first]].
