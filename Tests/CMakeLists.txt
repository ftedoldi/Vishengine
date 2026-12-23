# Two executables, so the tests that need no GPU can run anywhere (e.g. a CI machine without a display):
#   VishengineUnitTests - engine logic and editor panels, driven headlessly (GLFW null platform, ImGui without renderer)
#   VishengineGpuTests  - everything that needs a GPU that runs Vulkan, up to running the whole application
# The GPU tests are skipped when there is none, unless VISHENGINE_REQUIRE_GPU=1 is in the environment.

set(INSTALL_GTEST OFF CACHE BOOL "Install GoogleTest")
set(BUILD_GMOCK ON CACHE BOOL "Build GoogleMock")
# Use the same C runtime as the engine on MSVC.
set(gtest_force_shared_crt ON CACHE BOOL "Use the shared C runtime in GoogleTest")
add_subdirectory(${PROJECT_SOURCE_DIR}/Libs/googletest ${PROJECT_BINARY_DIR}/Libs/googletest EXCLUDE_FROM_ALL)

# Same standard as the tests: GoogleTest only provides the char8_t printers when it is built as C++20 or later.
target_compile_features(gtest PUBLIC cxx_std_26)
target_compile_features(gmock PUBLIC cxx_std_26)

include(GoogleTest)

if(MINGW)
    # GoogleTest needs _Exit(), which some MinGW distributions declare but cannot link.
    include(CheckCXXSourceCompiles)
    check_cxx_source_compiles("#include <cstdlib>
int main() { std::_Exit(0); }" VISHENGINE_HAS_EXIT)
endif()

function(vishengine_add_tests target)
    add_executable(${target} ${ARGN})
    target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(${target} PRIVATE VishengineEditor GTest::gmock)
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/Tests)
    if(VISHENGINE_HAS_IPO)
        # With link-time optimization as the engine: MinGW's linker does not merge a template that both an LTO and a plain
        # object define (std::expected<Texture, std::string>), and fails with a multiple definition.
        set_property(TARGET ${target} PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
    endif()
    if(MINGW AND NOT VISHENGINE_HAS_EXIT)
        target_compile_definitions(${target} PRIVATE VISHENGINE_MISSING_EXIT)
    endif()
    if(MSVC)
        # std::getenv is fine here.
        target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    if(WIN32)
        add_custom_command(TARGET ${target} POST_BUILD
                COMMAND "$<IF:$<BOOL:$<TARGET_RUNTIME_DLLS:${target}>>,${CMAKE_COMMAND};-E;copy_if_different;$<TARGET_RUNTIME_DLLS:${target}>;$<TARGET_FILE_DIR:${target}>,${CMAKE_COMMAND};-E;true>"
                COMMAND_EXPAND_LISTS
        )
    endif()
endfunction()

file(GLOB SUPPORT_FILES CONFIGURE_DEPENDS Support/*.h Support/*.cpp)
file(GLOB UNIT_TESTS CONFIGURE_DEPENDS Unit/*.cpp Editor/*.cpp)
file(GLOB GPU_TESTS CONFIGURE_DEPENDS Gpu/*.cpp)

# The shaders of the tests are compiled to SPIR-V by glslc when the tests are built, into the TestSpirv folder next to the executables.
set(TEST_SHADER_DIRECTORY ${PROJECT_BINARY_DIR}/Tests/TestSpirv)
file(GLOB TEST_SHADER_SOURCES CONFIGURE_DEPENDS Shaders/*.comp Shaders/*.vert Shaders/*.frag)
foreach(shader ${TEST_SHADER_SOURCES})
    get_filename_component(shaderName ${shader} NAME)
    add_custom_command(
            OUTPUT ${TEST_SHADER_DIRECTORY}/${shaderName}.spv
            COMMAND ${CMAKE_COMMAND} -E make_directory ${TEST_SHADER_DIRECTORY}
            COMMAND Vulkan::glslc --target-env=vulkan1.3 -I ${CMAKE_CURRENT_SOURCE_DIR}/Shaders -I ${PROJECT_SOURCE_DIR}/Shaders/GlslShaders/Common -o ${TEST_SHADER_DIRECTORY}/${shaderName}.spv ${shader}
            DEPENDS ${shader}
            COMMENT "Compiling ${shaderName} to SPIR-V"
            VERBATIM
    )
    list(APPEND TEST_SPIRV ${TEST_SHADER_DIRECTORY}/${shaderName}.spv)
endforeach()

# The culling shader of the engine with the test of the planes that always passes: a test compares what is drawn with and without culling.
set(CULLING_SHADER ${PROJECT_SOURCE_DIR}/Shaders/GlslShaders/Scene/CullInstances.glsl)
add_custom_command(
        OUTPUT ${TEST_SHADER_DIRECTORY}/CullEverything.spv
        COMMAND ${CMAKE_COMMAND} -E make_directory ${TEST_SHADER_DIRECTORY}
        COMMAND ${CMAKE_COMMAND} -DINPUT=${CULLING_SHADER} -DOUTPUT=${TEST_SHADER_DIRECTORY}/CullEverything.glsl -P ${CMAKE_CURRENT_SOURCE_DIR}/MakeCullEverything.cmake
        COMMAND Vulkan::glslc --target-env=vulkan1.3 -fshader-stage=compute -I ${PROJECT_SOURCE_DIR}/Shaders/GlslShaders/Scene
                -o ${TEST_SHADER_DIRECTORY}/CullEverything.spv ${TEST_SHADER_DIRECTORY}/CullEverything.glsl
        DEPENDS ${CULLING_SHADER} ${CMAKE_CURRENT_SOURCE_DIR}/MakeCullEverything.cmake
        COMMENT "Compiling CullEverything to SPIR-V"
        VERBATIM
)
list(APPEND TEST_SPIRV ${TEST_SHADER_DIRECTORY}/CullEverything.spv)
add_custom_target(VishengineTestShaders DEPENDS ${TEST_SPIRV})

vishengine_add_tests(VishengineUnitTests ${SUPPORT_FILES} ${UNIT_TESTS})
gtest_discover_tests(VishengineUnitTests
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS unit TIMEOUT 120)

# Everything that needs a GPU that runs Vulkan, with no window: the buffers, the pipelines, the physics and the scene that run on it.
vishengine_add_tests(VishengineGpuTests ${SUPPORT_FILES} ${GPU_TESTS})
add_dependencies(VishengineGpuTests VishengineTestShaders)
gtest_discover_tests(VishengineGpuTests
        DISCOVERY_TIMEOUT 60
        # One at a time: they share the GPU.
        PROPERTIES LABELS gpu TIMEOUT 180 RESOURCE_LOCK gpu)
