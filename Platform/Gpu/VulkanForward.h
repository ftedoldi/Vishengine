#pragma once

/// @file
/// @brief The names of the objects of Vulkan, declared as vulkan_core.h does: for a header that holds them and does not call Vulkan.

static_assert(sizeof(void*) == 8, "on 32 bits the handles of Vulkan are integers, all of the same type");

using VkInstance = struct VkInstance_T*;
using VkDebugUtilsMessengerEXT = struct VkDebugUtilsMessengerEXT_T*;
using VkSurfaceKHR = struct VkSurfaceKHR_T*;
using VkPhysicalDevice = struct VkPhysicalDevice_T*;
using VkDevice = struct VkDevice_T*;
using VkQueue = struct VkQueue_T*;
using VkCommandPool = struct VkCommandPool_T*;
using VkCommandBuffer = struct VkCommandBuffer_T*;
using VkSemaphore = struct VkSemaphore_T*;
using VkQueryPool = struct VkQueryPool_T*;
using VkBuffer = struct VkBuffer_T*;
using VkImage = struct VkImage_T*;
using VkImageView = struct VkImageView_T*;
using VkSampler = struct VkSampler_T*;
using VkShaderModule = struct VkShaderModule_T*;
using VkDescriptorSetLayout = struct VkDescriptorSetLayout_T*;
using VkPipelineLayout = struct VkPipelineLayout_T*;
using VkPipeline = struct VkPipeline_T*;
using VkSwapchainKHR = struct VkSwapchainKHR_T*;

/// @brief The ones of the memory allocator (Libs/VulkanMemoryAllocator).
using VmaAllocator = struct VmaAllocator_T*;
using VmaAllocation = struct VmaAllocation_T*;
