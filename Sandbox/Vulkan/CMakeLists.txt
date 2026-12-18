# A program outside the engine to learn Vulkan from scratch (see "Phase 0b" in Docs/Vulkan.md).
# The Vulkan SDK is found through the VULKAN_SDK environment variable, or through VISHENGINE_VULKAN_SDK for an SDK that is only unpacked.
# With neither, the folder build/toolchain/VulkanSDK (ignored by git, next to the compiler) is used if it exists.
set(VISHENGINE_VULKAN_SDK "" CACHE PATH "Folder of the Vulkan SDK, when the VULKAN_SDK environment variable does not name it")
set(UNPACKED_VULKAN_SDK "${CMAKE_SOURCE_DIR}/build/toolchain/VulkanSDK")
if(VISHENGINE_VULKAN_SDK)
    list(APPEND CMAKE_PREFIX_PATH "${VISHENGINE_VULKAN_SDK}")
elseif(NOT DEFINED ENV{VULKAN_SDK} AND EXISTS "${UNPACKED_VULKAN_SDK}")
    list(APPEND CMAKE_PREFIX_PATH "${UNPACKED_VULKAN_SDK}")
endif()

find_package(Vulkan COMPONENTS glslc)
if(NOT Vulkan_FOUND)
    message(STATUS "Vulkan SDK not found: the Vulkan sandbox is not built")
    return()
endif()

# An SDK that was not installed (so not registered) keeps its validation layer in Bin: main.cpp tells the loader.
get_filename_component(VULKAN_SDK_ROOT "${Vulkan_INCLUDE_DIR}/.." ABSOLUTE)
set(VULKAN_LAYER_DIRECTORY "")
if(EXISTS "${VULKAN_SDK_ROOT}/Bin/VkLayer_khronos_validation.json")
    set(VULKAN_LAYER_DIRECTORY "${VULKAN_SDK_ROOT}/Bin")
endif()

# The shaders are compiled to SPIR-V by glslc when the sandbox is built, into the Shaders folder next to the executable.
set(SANDBOX_SHADER_DIRECTORY ${CMAKE_BINARY_DIR}/Sandbox/Shaders)
set(SANDBOX_SHADERS Corners.comp Triangle.vert Triangle.frag)
foreach(shader ${SANDBOX_SHADERS})
    add_custom_command(
            OUTPUT ${SANDBOX_SHADER_DIRECTORY}/${shader}.spv
            COMMAND ${CMAKE_COMMAND} -E make_directory ${SANDBOX_SHADER_DIRECTORY}
            COMMAND Vulkan::glslc --target-env=vulkan1.3 -o ${SANDBOX_SHADER_DIRECTORY}/${shader}.spv ${CMAKE_CURRENT_SOURCE_DIR}/Shaders/${shader}
            DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Shaders/${shader}
            COMMENT "Compiling ${shader} to SPIR-V"
            VERBATIM
    )
    list(APPEND SANDBOX_SPIRV ${SANDBOX_SHADER_DIRECTORY}/${shader}.spv)
    list(APPEND SANDBOX_SHADER_SOURCES Shaders/${shader})
endforeach()

# The log and the paths of the engine, which do not depend on OpenGL.
add_executable(VulkanSandbox
        ${CMAKE_SOURCE_DIR}/Core/Log.cpp
        ${CMAKE_SOURCE_DIR}/Platform/Paths.cpp
        main.cpp
        Buffer.cpp
        Buffer.h
        Check.cpp
        Check.h
        ComputePipeline.cpp
        ComputePipeline.h
        Context.cpp
        Context.h
        GraphicsPipeline.cpp
        GraphicsPipeline.h
        Renderer.cpp
        Renderer.h
        ShaderModule.cpp
        ShaderModule.h
        Swapchain.cpp
        Swapchain.h
        ${SANDBOX_SHADER_SOURCES}
        ${SANDBOX_SPIRV}
)
target_link_libraries(VulkanSandbox PRIVATE Vulkan::Vulkan glfw)
target_compile_features(VulkanSandbox PRIVATE cxx_std_26)
target_include_directories(VulkanSandbox PRIVATE ${CMAKE_SOURCE_DIR})
target_compile_definitions(VulkanSandbox PRIVATE
        VULKAN_LAYER_DIRECTORY="${VULKAN_LAYER_DIRECTORY}"
        PROJECT_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
)

if(MSVC)
    target_compile_options(VulkanSandbox PRIVATE /W4 /utf-8)
else()
    # A Vulkan struct is filled by the names of the fields it needs (designated initializers), the others are 0 on purpose.
    target_compile_options(VulkanSandbox PRIVATE -Wall -Wextra -Wpedantic -Wno-missing-field-initializers)
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # The runtime inside the program, as the engine has it through assimp: with the DLLs, a run from CLion loads the older ones of its own MinGW.
    target_link_options(VulkanSandbox PRIVATE -static)
endif()

set_target_properties(VulkanSandbox PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Sandbox)
