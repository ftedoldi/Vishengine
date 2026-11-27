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

# -----------------------------
# Dependencies
# -----------------------------
add_subdirectory(Libs/glfw)
add_subdirectory(Libs/assimp)
add_subdirectory(Libs/entt)

find_package(OpenGL REQUIRED)

# -----------------------------
# GLAD
# -----------------------------
add_library(glad Libs/glad/src/gl.c)
target_include_directories(glad PUBLIC Libs/glad/include)

if(NOT WIN32)
    target_link_libraries(glad PUBLIC dl)
endif()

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
        Libs/imgui/backends/imgui_impl_opengl3.cpp
)

target_link_libraries(imgui PUBLIC glfw OpenGL::GL)

# -----------------------------
# ImGuizmo
# -----------------------------
add_library(imguizmo Libs/imguizmo/src/ImGuizmo.cpp)
target_include_directories(imguizmo PUBLIC Libs/imguizmo/src)
target_link_libraries(imguizmo PUBLIC imgui)
target_compile_features(imguizmo PRIVATE cxx_std_20)

# -----------------------------
# Project files
# -----------------------------
file(GLOB PROJECT_HEADERS
        Camera/*.h
        Core/*.h
        Debug/*.h
        Editor/*.h
        Utils/*.h
        Math/*.h
        Shaders/*.h
        Material/*.h
        Platform/*.h
        Controllers/*.h
        Components/*.h
        Components/Camera/*.h
        Components/Debug/*.h
        Components/Lights/*.h
        Components/Transforms/*.h
        Systems/*.h
        InputManager/*.h
        Events/*.h
        DataStructures/*.h
        RenderingComponents/*.h
        Coordinates/*.h
        ./*.h
)

file(GLOB PROJECT_SOURCES
        Camera/*.cpp
        Core/*.cpp
        Debug/*.cpp
        Editor/*.cpp
        Utils/*.cpp
        Math/*.cpp
        Shaders/*.cpp
        Material/*.cpp
        Platform/*.cpp
        Controllers/*.cpp
        Components/*.cpp
        Components/Camera/*.cpp
        Components/Debug/*.cpp
        Components/Lights/*.cpp
        Components/Transforms/*.cpp
        Systems/*.cpp
        InputManager/*.cpp
        Events/*.cpp
        DataStructures/*.cpp
        RenderingComponents/*.cpp
        Coordinates/*.cpp
        ./*.cpp
)

file(GLOB PROJECT_SHADERS
        Shaders/GlslShaders/*.glsl
)

file(GLOB PROJECT_CONFIGS
        CMakeLists.txt
        README.md
        .gitattributes
        .gitignore
        .gitmodules
)

# -----------------------------
# Executable
# -----------------------------
add_executable(${PROJECT_NAME}
        ${PROJECT_SOURCES}
        ${PROJECT_HEADERS}
        ${PROJECT_SHADERS}
        ${PROJECT_CONFIGS}
)

# -----------------------------
# Include directories
# -----------------------------
target_include_directories(${PROJECT_NAME} PRIVATE
        ${CMAKE_SOURCE_DIR}
        Libs/glfw/include
        Libs/assimp/include
        Libs/stb
        Libs/glm
        Libs/entt/src
        Libs/unordered_dense/include
)

# -----------------------------
# Compiler settings
# -----------------------------
target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_20)

if(MSVC)
    # /utf-8: sources are UTF-8 (e.g. the degree sign shown in the inspector).
    target_compile_options(${PROJECT_NAME} PRIVATE /W4 /utf-8)
    target_link_options(${PROJECT_NAME} PRIVATE $<$<CONFIG:Debug>:/DEBUG:FASTLINK>)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()

# -----------------------------
# Definitions
# -----------------------------
target_compile_definitions(${PROJECT_NAME} PRIVATE
        GLFW_INCLUDE_NONE
        PROJECT_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
        GLM_FORCE_QUAT_DATA_XYZW
)

# -----------------------------
# Linking
# -----------------------------
target_link_libraries(${PROJECT_NAME} PRIVATE
        assimp
        glfw
        EnTT::EnTT
        imgui
        imguizmo
        glad
        OpenGL::GL
)

# -----------------------------
# Output directory
# -----------------------------
set_target_properties(${PROJECT_NAME} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/${PROJECT_NAME}
)

# -----------------------------
# Runtime resources
# -----------------------------
# Copy the shaders and assets next to the executable so the build output is self-contained (see Platform/Paths.h).
# A custom target runs on every build, so editing a shader alone is enough to refresh the copy.
add_custom_target(${PROJECT_NAME}Resources
        COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
                ${CMAKE_SOURCE_DIR}/Shaders/GlslShaders
                $<TARGET_FILE_DIR:${PROJECT_NAME}>/Shaders/GlslShaders
        COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
                ${CMAKE_SOURCE_DIR}/Assets
                $<TARGET_FILE_DIR:${PROJECT_NAME}>/Assets
        # Editor fonts (Apache 2.0, shipped with Dear ImGui).
        COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:${PROJECT_NAME}>/Fonts
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${CMAKE_SOURCE_DIR}/Libs/imgui/misc/fonts/Roboto-Medium.ttf
                ${CMAKE_SOURCE_DIR}/Libs/imgui/misc/fonts/Cousine-Regular.ttf
                $<TARGET_FILE_DIR:${PROJECT_NAME}>/Fonts
        COMMENT "Copying shaders, assets and fonts next to ${PROJECT_NAME}"
        VERBATIM
)
add_dependencies(${PROJECT_NAME} ${PROJECT_NAME}Resources)

# On Windows, shared dependencies (e.g. assimp) must sit next to the executable to be found at startup.
if(WIN32)
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
            COMMAND "$<IF:$<BOOL:$<TARGET_RUNTIME_DLLS:${PROJECT_NAME}>>,${CMAKE_COMMAND};-E;copy_if_different;$<TARGET_RUNTIME_DLLS:${PROJECT_NAME}>;$<TARGET_FILE_DIR:${PROJECT_NAME}>,${CMAKE_COMMAND};-E;true>"
            COMMAND_EXPAND_LISTS
    )
endif()