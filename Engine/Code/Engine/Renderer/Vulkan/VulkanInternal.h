// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#define WIN32_LEAN_AND_MEAN
#if !defined(NOMINMAX)
	#define NOMINMAX
#endif
#include <windows.h>

// Functions are loaded from vulkan-1.dll at runtime (see VulkanFunctions.cpp), so the exe still starts on a machine
// without a Vulkan driver and the renderer falls back to D3D11
#define VK_NO_PROTOTYPES
#define VK_USE_PLATFORM_WIN32_KHR
#include <vulkan/vulkan.h>



//----------------------------------------------------------------------------------------------------------------------
// Loaded with vkGetInstanceProcAddr(nullptr, ...)
#define VULKAN_GLOBAL_FUNCTIONS(X)						\
	X(vkCreateInstance)									\
	X(vkEnumerateInstanceExtensionProperties)			\
	X(vkEnumerateInstanceLayerProperties)				\
	X(vkEnumerateInstanceVersion)



//----------------------------------------------------------------------------------------------------------------------
// Loaded with vkGetInstanceProcAddr(instance, ...)
#define VULKAN_INSTANCE_FUNCTIONS(X)					\
	X(vkDestroyInstance)								\
	X(vkEnumeratePhysicalDevices)						\
	X(vkGetPhysicalDeviceProperties)					\
	X(vkGetPhysicalDeviceProperties2)					\
	X(vkGetPhysicalDeviceFeatures)						\
	X(vkGetPhysicalDeviceFeatures2)						\
	X(vkGetPhysicalDeviceQueueFamilyProperties)			\
	X(vkGetPhysicalDeviceMemoryProperties)				\
	X(vkGetPhysicalDeviceFormatProperties)				\
	X(vkEnumerateDeviceExtensionProperties)				\
	X(vkCreateDevice)									\
	X(vkGetDeviceProcAddr)								\
	X(vkDestroySurfaceKHR)								\
	X(vkGetPhysicalDeviceSurfaceSupportKHR)				\
	X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR)		\
	X(vkGetPhysicalDeviceSurfaceFormatsKHR)				\
	X(vkGetPhysicalDeviceSurfacePresentModesKHR)		\
	X(vkCreateWin32SurfaceKHR)							\
	X(vkGetPhysicalDeviceWin32PresentationSupportKHR)



//----------------------------------------------------------------------------------------------------------------------
// Instance functions that may be missing (debug utils only exists when the extension is enabled)
#define VULKAN_OPTIONAL_INSTANCE_FUNCTIONS(X)			\
	X(vkCreateDebugUtilsMessengerEXT)					\
	X(vkDestroyDebugUtilsMessengerEXT)					\
	X(vkSetDebugUtilsObjectNameEXT)



//----------------------------------------------------------------------------------------------------------------------
// Loaded with vkGetDeviceProcAddr(device, ...)
#define VULKAN_DEVICE_FUNCTIONS(X)						\
	X(vkDestroyDevice)									\
	X(vkGetDeviceQueue)									\
	X(vkDeviceWaitIdle)									\
	X(vkQueueSubmit2)									\
	X(vkQueueWaitIdle)									\
	X(vkQueuePresentKHR)								\
	X(vkCreateSwapchainKHR)								\
	X(vkDestroySwapchainKHR)							\
	X(vkGetSwapchainImagesKHR)							\
	X(vkAcquireNextImageKHR)							\
	X(vkCreateCommandPool)								\
	X(vkDestroyCommandPool)								\
	X(vkResetCommandPool)								\
	X(vkAllocateCommandBuffers)							\
	X(vkBeginCommandBuffer)								\
	X(vkEndCommandBuffer)								\
	X(vkCreateFence)									\
	X(vkDestroyFence)									\
	X(vkWaitForFences)									\
	X(vkResetFences)									\
	X(vkCreateSemaphore)								\
	X(vkDestroySemaphore)								\
	X(vkCreateBuffer)									\
	X(vkDestroyBuffer)									\
	X(vkGetBufferMemoryRequirements)					\
	X(vkAllocateMemory)									\
	X(vkFreeMemory)										\
	X(vkBindBufferMemory)								\
	X(vkMapMemory)										\
	X(vkCreateImage)									\
	X(vkDestroyImage)									\
	X(vkGetImageMemoryRequirements)						\
	X(vkBindImageMemory)								\
	X(vkCreateImageView)								\
	X(vkDestroyImageView)								\
	X(vkCreateSampler)									\
	X(vkDestroySampler)									\
	X(vkCreateShaderModule)								\
	X(vkDestroyShaderModule)							\
	X(vkCreateDescriptorSetLayout)						\
	X(vkDestroyDescriptorSetLayout)						\
	X(vkCreatePipelineLayout)							\
	X(vkDestroyPipelineLayout)							\
	X(vkCreateGraphicsPipelines)						\
	X(vkDestroyPipeline)								\
	X(vkCreateQueryPool)								\
	X(vkDestroyQueryPool)								\
	X(vkGetQueryPoolResults)							\
	X(vkCmdResetQueryPool)								\
	X(vkCmdWriteTimestamp2)								\
	X(vkCmdPipelineBarrier2)							\
	X(vkCmdBeginRendering)								\
	X(vkCmdEndRendering)								\
	X(vkCmdClearAttachments)							\
	X(vkCmdBlitImage)									\
	X(vkCmdCopyBufferToImage)							\
	X(vkCmdBindPipeline)								\
	X(vkCmdBindVertexBuffers2)							\
	X(vkCmdSetViewport)									\
	X(vkCmdSetScissor)									\
	X(vkCmdSetCullMode)									\
	X(vkCmdSetFrontFace)								\
	X(vkCmdSetDepthTestEnable)							\
	X(vkCmdSetDepthWriteEnable)							\
	X(vkCmdSetDepthCompareOp)							\
	X(vkCmdPushDescriptorSetKHR)						\
	X(vkCmdDraw)



//----------------------------------------------------------------------------------------------------------------------
#define VULKAN_DECLARE_FUNCTION(name) extern PFN_##name name;
VULKAN_GLOBAL_FUNCTIONS(VULKAN_DECLARE_FUNCTION)
VULKAN_INSTANCE_FUNCTIONS(VULKAN_DECLARE_FUNCTION)
VULKAN_OPTIONAL_INSTANCE_FUNCTIONS(VULKAN_DECLARE_FUNCTION)
VULKAN_DEVICE_FUNCTIONS(VULKAN_DECLARE_FUNCTION)
#undef VULKAN_DECLARE_FUNCTION



//----------------------------------------------------------------------------------------------------------------------
namespace VulkanFunctions
{
	bool LoadLibraryAndGlobalFunctions(); // False if there's no vulkan-1.dll. Safe to call more than once.
	bool LoadInstanceFunctions(VkInstance instance);
	bool LoadDeviceFunctions(VkDevice device);
}



//----------------------------------------------------------------------------------------------------------------------
#define VK_CHECK(call, errorMessageText)																\
{																										\
	VkResult const vkCheckResult = (call);																\
	ASSERT_OR_DIE(vkCheckResult == VK_SUCCESS, StringUtils::StringF("%s (VkResult %i)", errorMessageText, (int) vkCheckResult)); \
}



//----------------------------------------------------------------------------------------------------------------------
// The register shifts DXC applies when compiling HLSL (see VulkanShader), so b#, t# and s# all live in descriptor set 0
constexpr uint32_t VULKAN_CONSTANT_BUFFER_BINDING_SHIFT	= 0;
constexpr uint32_t VULKAN_TEXTURE_BINDING_SHIFT			= 16;
constexpr uint32_t VULKAN_SAMPLER_BINDING_SHIFT			= 32;
constexpr uint32_t VULKAN_UAV_BINDING_SHIFT				= 48;

constexpr int VULKAN_MAX_CONSTANT_BUFFER_SLOTS	= 12;	// b0-b11
constexpr int VULKAN_MAX_TEXTURE_SLOTS			= 8;	// t0-t7 (push descriptors cap the set at 32 descriptors)

constexpr VkFormat VULKAN_COLOR_TARGET_FORMAT	= VK_FORMAT_R8G8B8A8_UNORM;
constexpr VkFormat VULKAN_DEPTH_TARGET_FORMAT	= VK_FORMAT_D32_SFLOAT;

#endif // RENDERER_VULKAN
