# Two executables, so the tests that need no GPU can run anywhere (e.g. a CI machine without a display):
#   VishengineUnitTests   - engine logic and editor panels, driven headlessly (GLFW null platform, ImGui without renderer)
#   VishengineOpenGLTests - everything that needs a real OpenGL 4.6 context, up to running the whole application
# The OpenGL tests are skipped when a context cannot be created, unless VISHENGINE_REQUIRE_OPENGL=1 is in the environment.

set(INSTALL_GTEST OFF CACHE BOOL "Install GoogleTest")
set(BUILD_GMOCK ON CACHE BOOL "Build GoogleMock")
# Use the same C runtime as the engine on MSVC.
set(gtest_force_shared_crt ON CACHE BOOL "Use the shared C runtime in GoogleTest")
add_subdirectory(${CMAKE_SOURCE_DIR}/Libs/googletest ${CMAKE_BINARY_DIR}/Libs/googletest EXCLUDE_FROM_ALL)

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
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Tests)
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
file(GLOB OPENGL_TESTS CONFIGURE_DEPENDS OpenGL/*.cpp)

vishengine_add_tests(VishengineUnitTests ${SUPPORT_FILES} ${UNIT_TESTS})
gtest_discover_tests(VishengineUnitTests
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS unit TIMEOUT 120)

vishengine_add_tests(VishengineOpenGLTests ${SUPPORT_FILES} ${OPENGL_TESTS})
gtest_discover_tests(VishengineOpenGLTests
        DISCOVERY_TIMEOUT 60
        # One at a time: they share the GPU, the window system and the keyboard focus.
        PROPERTIES LABELS opengl TIMEOUT 180 RESOURCE_LOCK opengl)
