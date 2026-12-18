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

find_package(Vulkan)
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

add_executable(VulkanSandbox
        main.cpp
        Check.cpp
        Check.h
        Context.cpp
        Context.h
        Swapchain.cpp
        Swapchain.h
)
target_link_libraries(VulkanSandbox PRIVATE Vulkan::Vulkan glfw)
target_compile_features(VulkanSandbox PRIVATE cxx_std_26)
target_compile_definitions(VulkanSandbox PRIVATE VULKAN_LAYER_DIRECTORY="${VULKAN_LAYER_DIRECTORY}")

if(MSVC)
    target_compile_options(VulkanSandbox PRIVATE /W4 /utf-8)
else()
    # A Vulkan struct is filled by the names of the fields it needs (designated initializers), the others are 0 on purpose.
    target_compile_options(VulkanSandbox PRIVATE -Wall -Wextra -Wpedantic -Wno-missing-field-initializers)
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # The part of std::print that writes to a Windows terminal is in libstdc++exp, which GCC does not link by itself.
    target_link_libraries(VulkanSandbox PRIVATE stdc++exp)
    # The runtime inside the program, as the engine has it through assimp: with the DLLs, a run from CLion loads the older ones of its own MinGW.
    target_link_options(VulkanSandbox PRIVATE -static)
endif()

set_target_properties(VulkanSandbox PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Sandbox)
