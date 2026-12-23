# A program outside the engine to learn Vulkan from scratch (see "Phase 0b" in Docs/Vulkan.md).
# The Vulkan SDK, and the folder of its validation layer, are found by the CMakeLists.txt of the root.

# The shaders are compiled to SPIR-V by glslc when the sandbox is built, into the Shaders folder next to the executable.
set(SANDBOX_SHADER_DIRECTORY ${PROJECT_BINARY_DIR}/Sandbox/Shaders)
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

# The log and the paths of the engine, which need no GPU.
add_executable(VulkanSandbox
        ${PROJECT_SOURCE_DIR}/Core/Log.cpp
        ${PROJECT_SOURCE_DIR}/Platform/Paths.cpp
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
target_include_directories(VulkanSandbox PRIVATE ${PROJECT_SOURCE_DIR})
target_compile_definitions(VulkanSandbox PRIVATE
        VULKAN_LAYER_DIRECTORY="${VULKAN_LAYER_DIRECTORY}"
        PROJECT_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
        # Paths.cpp names them, though the sandbox looks for its shaders next to its executable.
        VISHENGINE_SPIRV_DIRECTORY="${PROJECT_BINARY_DIR}/Spirv"
        VISHENGINE_RESOURCE_ROOT="${VISHENGINE_RESOURCE_ROOT}"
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

set_target_properties(VulkanSandbox PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/Sandbox)
