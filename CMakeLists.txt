cmake_minimum_required(VERSION 3.28)
project(Vishengine)

# -----------------------------
# Options for dependencies
# -----------------------------
# Cache defaults for the submodules' own options; they can still be overridden from the command line.
set(GLFW_BUILD_DOCS OFF CACHE BOOL "Build the GLFW documentation")
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "Build the GLFW example programs")
set(GLFW_BUILD_TESTS OFF CACHE BOOL "Build the GLFW test programs")

set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "Build the Assimp command line tools")
set(ASSIMP_BUILD_SAMPLES OFF CACHE BOOL "Build the Assimp samples")
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "Build the Assimp tests")
# New compilers find new warnings in the pinned version (e.g. GCC 15 in Release), which must not break the build.
set(ASSIMP_WARNINGS_AS_ERRORS OFF CACHE BOOL "Treat the Assimp warnings as errors")

option(VISHENGINE_BUILD_TESTS "Build the Vishengine automated tests (requires the Libs/googletest submodule)" ${PROJECT_IS_TOP_LEVEL})

# -----------------------------
# Dependencies
# -----------------------------
add_subdirectory(Libs/glfw)
add_subdirectory(Libs/assimp)
add_subdirectory(Libs/entt)

find_package(Threads REQUIRED)

# -----------------------------
# Vulkan
# -----------------------------
# The Vulkan SDK is found through the VULKAN_SDK environment variable, or through VISHENGINE_VULKAN_SDK for an SDK that is only unpacked.
# With neither, the folder build/toolchain/VulkanSDK (ignored by git, next to the compiler) is used if it exists.
# glslc compiles the shaders to SPIR-V when the engine is built.
set(VISHENGINE_VULKAN_SDK "" CACHE PATH "Folder of the Vulkan SDK, when the VULKAN_SDK environment variable does not name it")
set(UNPACKED_VULKAN_SDK "${CMAKE_SOURCE_DIR}/build/toolchain/VulkanSDK")
if(VISHENGINE_VULKAN_SDK)
    list(APPEND CMAKE_PREFIX_PATH "${VISHENGINE_VULKAN_SDK}")
elseif(NOT DEFINED ENV{VULKAN_SDK} AND EXISTS "${UNPACKED_VULKAN_SDK}")
    list(APPEND CMAKE_PREFIX_PATH "${UNPACKED_VULKAN_SDK}")
endif()
find_package(Vulkan REQUIRED COMPONENTS glslc)

# An SDK that was not installed (so not registered) keeps its validation layer in Bin: the engine tells the loader where it is.
get_filename_component(VULKAN_SDK_ROOT "${Vulkan_INCLUDE_DIR}/.." ABSOLUTE)
set(VULKAN_LAYER_DIRECTORY "")
if(EXISTS "${VULKAN_SDK_ROOT}/Bin/VkLayer_khronos_validation.json")
    set(VULKAN_LAYER_DIRECTORY "${VULKAN_SDK_ROOT}/Bin")
endif()

# -----------------------------
# yyjson: the scene files. See Docs/Serialization.md.
# -----------------------------
add_library(yyjson Libs/yyjson/src/yyjson.c)
target_include_directories(yyjson SYSTEM PUBLIC Libs/yyjson/src)

# -----------------------------
# ImGui
# -----------------------------
add_library(imgui
        Libs/imgui/imgui.cpp
        Libs/imgui/imgui_draw.cpp
        Libs/imgui/imgui_tables.cpp
        Libs/imgui/imgui_widgets.cpp
)

target_include_directories(imgui PUBLIC Libs/imgui)

target_sources(imgui PRIVATE
        Libs/imgui/backends/imgui_impl_glfw.cpp
        Libs/imgui/backends/imgui_impl_vulkan.cpp
)

target_link_libraries(imgui PUBLIC glfw Vulkan::Vulkan)

# -----------------------------
# ImGuizmo
# -----------------------------
add_library(imguizmo Libs/imguizmo/src/ImGuizmo.cpp)
target_include_directories(imguizmo PUBLIC Libs/imguizmo/src)
target_link_libraries(imguizmo PUBLIC imgui)
target_compile_features(imguizmo PRIVATE cxx_std_26)

# -----------------------------
# Project files
# -----------------------------
# CONFIGURE_DEPENDS: the build notices added and removed files on its own, without having to reload CMake.
# The subfolders too. The root alone: its own glob, or it would take the build folders.
file(GLOB_RECURSE PROJECT_HEADERS CONFIGURE_DEPENDS
        AssetStores/*.h
        Camera/*.h
        Components/*.h
        Coordinates/*.h
        Core/*.h
        DataStructures/*.h
        Debug/*.h
        Events/*.h
        Math/*.h
        Physics/*.h
        Platform/*.h
        RenderingComponents/*.h
        Resources/*.h
        Shaders/*.h
        Systems/*.h
        Threading/*.h
)
file(GLOB ROOT_PROJECT_HEADERS CONFIGURE_DEPENDS ./*.h)
list(APPEND PROJECT_HEADERS ${ROOT_PROJECT_HEADERS})

file(GLOB_RECURSE PROJECT_SOURCES CONFIGURE_DEPENDS
        AssetStores/*.cpp
        Camera/*.cpp
        Components/*.cpp
        Coordinates/*.cpp
        Core/*.cpp
        DataStructures/*.cpp
        Debug/*.cpp
        Events/*.cpp
        Math/*.cpp
        Physics/*.cpp
        Platform/*.cpp
        RenderingComponents/*.cpp
        Resources/*.cpp
        Shaders/*.cpp
        Systems/*.cpp
        Threading/*.cpp
)
file(GLOB ROOT_PROJECT_SOURCES CONFIGURE_DEPENDS ./*.cpp)
list(APPEND PROJECT_SOURCES ${ROOT_PROJECT_SOURCES})

file(GLOB_RECURSE PROJECT_SHADERS CONFIGURE_DEPENDS
        Shaders/GlslShaders/*.glsl
)

file(GLOB PROJECT_CONFIGS
        CMakeLists.txt
        README.md
        .gitattributes
        .gitignore
        .gitmodules
)

file(GLOB_RECURSE EDITOR_FILES CONFIGURE_DEPENDS Editor/*.h Editor/*.cpp)

# Everything but the entry points lives in libraries, so the tests can link it too.
list(FILTER PROJECT_SOURCES EXCLUDE REGEX "/(main|PlayerMain)[.]cpp$")

# -----------------------------
# Engine library
# -----------------------------
add_library(${PROJECT_NAME}Core STATIC
        ${PROJECT_SOURCES}
        ${PROJECT_HEADERS}
)

# -----------------------------
# Shaders
# -----------------------------
# Compiled to SPIR-V by glslc when the engine is built, into Spirv/ of the build folder; the build also copies them next to the executables
# (see Platform/Paths.h). A shader is recompiled when a file that it includes changes (glslc writes the list of them).
set(SHADER_DIRECTORY ${CMAKE_SOURCE_DIR}/Shaders/GlslShaders)
set(SPIRV_DIRECTORY ${CMAKE_BINARY_DIR}/Spirv)
set(COMPUTE_SHADERS Particles/ParticleConstraints Particles/ParticleRegions Particles/ParticleGrid Particles/ParticleContacts
        Particles/ParticleContactVelocities Particles/ParticleCarry Particles/ParticleAnchors Particles/ParticleIntegrate Particles/ParticleVelocities
        Particles/ClothVertices Scene/CullInstances)
set(VERTEX_SHADERS Scene/SceneVertex Scene/ShadowVertex Scene/PickingVertex Debug/LineVertex Debug/ParticleLinesVertex Screen/FullScreenVertex)
set(FRAGMENT_SHADERS Scene/SceneFragment Scene/EmptyFragment Scene/PickingFragment Debug/LineFragment Debug/CullingMaskFragment
        Debug/CullingOverlayFragment Screen/GaussianBlurFragment)
foreach(stageName compute vertex fragment)
    string(TOUPPER ${stageName} stageUpper)
    foreach(shaderFile ${${stageUpper}_SHADERS})
        # The sources are in folders, what is compiled is not.
        get_filename_component(shader ${shaderFile} NAME)
        add_custom_command(
                OUTPUT ${SPIRV_DIRECTORY}/${shader}.spv
                COMMAND ${CMAKE_COMMAND} -E make_directory ${SPIRV_DIRECTORY}
                COMMAND Vulkan::glslc -fshader-stage=${stageName} --target-env=vulkan1.3 -I ${SHADER_DIRECTORY}
                        -MD -MF ${SPIRV_DIRECTORY}/${shader}.spv.d -o ${SPIRV_DIRECTORY}/${shader}.spv ${SHADER_DIRECTORY}/${shaderFile}.glsl
                DEPENDS ${SHADER_DIRECTORY}/${shaderFile}.glsl
                DEPFILE ${SPIRV_DIRECTORY}/${shader}.spv.d
                COMMENT "Compiling ${shaderFile}.glsl to SPIR-V"
                VERBATIM
        )
        list(APPEND SPIRV_FILES ${SPIRV_DIRECTORY}/${shader}.spv)
    endforeach()
endforeach()
add_custom_target(${PROJECT_NAME}Shaders DEPENDS ${SPIRV_FILES})
add_dependencies(${PROJECT_NAME}Core ${PROJECT_NAME}Shaders)

# -----------------------------
# Include directories
# -----------------------------
target_include_directories(${PROJECT_NAME}Core PUBLIC
        ${CMAKE_SOURCE_DIR}
        Libs/glfw/include
        Libs/assimp/include
        Libs/stb
        Libs/glm
        Libs/unordered_dense/include
)
# SYSTEM: entt::meta_factory::func leaves a field of its own node to its default, and -Wextra would warn in every file
# that registers a function.
target_include_directories(${PROJECT_NAME}Core SYSTEM PUBLIC Libs/entt/src)

# -----------------------------
# Compiler settings
# -----------------------------
target_compile_features(${PROJECT_NAME}Core PUBLIC cxx_std_26)

if(MSVC)
    # /utf-8: sources are UTF-8 (e.g. the degree sign shown in the inspector).
    target_compile_options(${PROJECT_NAME}Core PUBLIC /W4 /utf-8)
else()
    target_compile_options(${PROJECT_NAME}Core PUBLIC -Wall -Wextra -Wpedantic)
    # A Vulkan struct is filled by the names of the fields it needs (designated initializers), the others are 0 on purpose: the files
    # that call Vulkan do not hear of the fields they leave out.
    file(GLOB VULKAN_SOURCES CONFIGURE_DEPENDS Platform/Gpu/*.cpp Editor/ImGuiVulkanBackend.cpp)
    set_source_files_properties(${VULKAN_SOURCES} PROPERTIES COMPILE_OPTIONS -Wno-missing-field-initializers)
endif()

# The descriptions of the components are filled by the static reflection of C++26 (P2996), which GCC has from 16 behind
# -freflection. See Docs/Reflection.md.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    if(CMAKE_CXX_COMPILER_VERSION VERSION_LESS 16)
        message(FATAL_ERROR "Vishengine needs GCC 16 or newer, for the reflection of C++26; this is GCC ${CMAKE_CXX_COMPILER_VERSION}")
    endif()
    target_compile_options(${PROJECT_NAME}Core PUBLIC $<$<COMPILE_LANGUAGE:CXX>:-freflection>)
endif()

# -----------------------------
# Definitions
# -----------------------------
target_compile_definitions(${PROJECT_NAME}Core PUBLIC
        GLFW_INCLUDE_NONE
        PROJECT_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
        GLM_FORCE_QUAT_DATA_XYZW
        # Clip space depth from 0 to 1, as Vulkan has it.
        GLM_FORCE_DEPTH_ZERO_TO_ONE
        VULKAN_LAYER_DIRECTORY="${VULKAN_LAYER_DIRECTORY}"
        VISHENGINE_SPIRV_DIRECTORY="${CMAKE_BINARY_DIR}/Spirv"
)

# -----------------------------
# Linking
# -----------------------------
target_link_libraries(${PROJECT_NAME}Core PUBLIC
        assimp
        glfw
        EnTT::EnTT
        Vulkan::Vulkan
        Threads::Threads
)
# Only the sources of Core see yyjson: the rest reads and writes scenes through Core.
target_link_libraries(${PROJECT_NAME}Core PRIVATE yyjson)

# The memory allocator: one header, whose implementation is in Platform/Gpu/VulkanMemoryAllocator.cpp. A system include: its warnings are not ours.
target_include_directories(${PROJECT_NAME}Core SYSTEM PUBLIC Libs/VulkanMemoryAllocator/include)

# -----------------------------
# Editor library
# -----------------------------
# The engine does not depend on it: an application can do without.
add_library(${PROJECT_NAME}Editor STATIC ${EDITOR_FILES})
target_link_libraries(${PROJECT_NAME}Editor PUBLIC
        ${PROJECT_NAME}Core
        imgui
        imguizmo
)

# -----------------------------
# Executables
# -----------------------------
# The editor, and the player: the engine without the editor. They share the output directory, and the resources in it.
add_executable(${PROJECT_NAME}
        main.cpp
        ${PROJECT_SHADERS}
        ${PROJECT_CONFIGS}
)
target_link_libraries(${PROJECT_NAME} PRIVATE ${PROJECT_NAME}Editor)

add_executable(${PROJECT_NAME}Player PlayerMain.cpp)
target_link_libraries(${PROJECT_NAME}Player PRIVATE ${PROJECT_NAME}Core)

# Measures the engine with large scenes made from code; to be run in Release (see Benchmarks/).
file(GLOB BENCHMARK_FILES CONFIGURE_DEPENDS Benchmarks/*.cpp)
add_executable(${PROJECT_NAME}Benchmarks ${BENCHMARK_FILES})
target_link_libraries(${PROJECT_NAME}Benchmarks PRIVATE ${PROJECT_NAME}Core)

# Measures the ParticleSolver alone, with no window: to be run in Release (see Benchmarks/Physics/).
file(GLOB PHYSICS_BENCHMARK_FILES CONFIGURE_DEPENDS Benchmarks/Physics/*.cpp)
add_executable(${PROJECT_NAME}PhysicsBenchmarks ${PHYSICS_BENCHMARK_FILES})
target_link_libraries(${PROJECT_NAME}PhysicsBenchmarks PRIVATE ${PROJECT_NAME}Core)

# Measures the writing and the reading of the scene files, with no window: to be run in Release (see Benchmarks/Serialization/).
file(GLOB SCENE_BENCHMARK_FILES CONFIGURE_DEPENDS Benchmarks/Serialization/*.cpp)
add_executable(${PROJECT_NAME}SceneBenchmarks ${SCENE_BENCHMARK_FILES})
target_link_libraries(${PROJECT_NAME}SceneBenchmarks PRIVATE ${PROJECT_NAME}Core)

foreach(application ${PROJECT_NAME} ${PROJECT_NAME}Player ${PROJECT_NAME}Benchmarks ${PROJECT_NAME}PhysicsBenchmarks ${PROJECT_NAME}SceneBenchmarks)
    if(MSVC)
        target_link_options(${application} PRIVATE $<$<CONFIG:Debug>:/DEBUG:FASTLINK>)
    endif()
    set_target_properties(${application} PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/${PROJECT_NAME}
    )
endforeach()

# -----------------------------
# Link-time optimization
# -----------------------------
# Every function is defined in a .cpp, also a one-line getter (see .claude/skills/cpp-modern-ecs): in Release the linker inlines
# them across files, as the compiler did when they were in the headers.
include(CheckIPOSupported)
check_ipo_supported(RESULT VISHENGINE_HAS_IPO OUTPUT VISHENGINE_IPO_ERROR LANGUAGES CXX)
if(VISHENGINE_HAS_IPO)
    set_property(TARGET ${PROJECT_NAME}Core ${PROJECT_NAME}Editor ${PROJECT_NAME} ${PROJECT_NAME}Player ${PROJECT_NAME}Benchmarks
            ${PROJECT_NAME}PhysicsBenchmarks ${PROJECT_NAME}SceneBenchmarks PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
else()
    message(STATUS "No link-time optimization: ${VISHENGINE_IPO_ERROR}")
endif()

# -----------------------------
# Runtime resources
# -----------------------------
# Copy the compiled shaders and the assets next to the executable so the build output is self-contained (see Platform/Paths.h).
# A custom target runs on every build, so editing a shader alone is enough to refresh the copy.
add_custom_target(${PROJECT_NAME}Resources
        COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
                ${CMAKE_BINARY_DIR}/Spirv
                $<TARGET_FILE_DIR:${PROJECT_NAME}>/Spirv
        COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
                ${CMAKE_SOURCE_DIR}/Assets
                $<TARGET_FILE_DIR:${PROJECT_NAME}>/Assets
        # Editor fonts (Apache 2.0, shipped with Dear ImGui).
        COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:${PROJECT_NAME}>/Fonts
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${CMAKE_SOURCE_DIR}/Libs/imgui/misc/fonts/Roboto-Medium.ttf
                ${CMAKE_SOURCE_DIR}/Libs/imgui/misc/fonts/Cousine-Regular.ttf
                $<TARGET_FILE_DIR:${PROJECT_NAME}>/Fonts
        COMMENT "Copying the compiled shaders, assets and fonts next to ${PROJECT_NAME}"
        VERBATIM
)
add_dependencies(${PROJECT_NAME}Resources ${PROJECT_NAME}Shaders)
add_dependencies(${PROJECT_NAME} ${PROJECT_NAME}Resources)
add_dependencies(${PROJECT_NAME}Player ${PROJECT_NAME}Resources)
add_dependencies(${PROJECT_NAME}Benchmarks ${PROJECT_NAME}Resources)

# On Windows, shared dependencies (e.g. assimp) must sit next to the executable to be found at startup.
if(WIN32)
    foreach(application ${PROJECT_NAME} ${PROJECT_NAME}Player ${PROJECT_NAME}Benchmarks ${PROJECT_NAME}PhysicsBenchmarks ${PROJECT_NAME}SceneBenchmarks)
        add_custom_command(TARGET ${application} POST_BUILD
                COMMAND "$<IF:$<BOOL:$<TARGET_RUNTIME_DLLS:${PROJECT_NAME}>>,${CMAKE_COMMAND};-E;copy_if_different;$<TARGET_RUNTIME_DLLS:${PROJECT_NAME}>;$<TARGET_FILE_DIR:${application}>,${CMAKE_COMMAND};-E;true>"
                COMMAND_EXPAND_LISTS
        )
    endforeach()
endif()

# -----------------------------
# Vulkan sandbox
# -----------------------------
# A program outside the engine to learn Vulkan (see Docs/Vulkan.md).
option(VISHENGINE_BUILD_SANDBOX "Build the Vulkan sandbox (requires the Vulkan SDK)" ${PROJECT_IS_TOP_LEVEL})
if(VISHENGINE_BUILD_SANDBOX)
    add_subdirectory(Sandbox/Vulkan)
endif()

# -----------------------------
# Tests
# -----------------------------
if(VISHENGINE_BUILD_TESTS)
    if(EXISTS ${CMAKE_SOURCE_DIR}/Libs/googletest/CMakeLists.txt)
        enable_testing()
        add_subdirectory(Tests)
    else()
        message(WARNING "Libs/googletest is missing, the tests will not be built. Run: git submodule update --init Libs/googletest")
    endif()
endif()
