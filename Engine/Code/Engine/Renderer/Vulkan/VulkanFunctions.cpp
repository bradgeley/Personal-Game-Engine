// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "VulkanInternal.h"



//----------------------------------------------------------------------------------------------------------------------
#define VULKAN_DEFINE_FUNCTION(name) PFN_##name name = nullptr;
VULKAN_GLOBAL_FUNCTIONS(VULKAN_DEFINE_FUNCTION)
VULKAN_INSTANCE_FUNCTIONS(VULKAN_DEFINE_FUNCTION)
VULKAN_OPTIONAL_INSTANCE_FUNCTIONS(VULKAN_DEFINE_FUNCTION)
VULKAN_DEVICE_FUNCTIONS(VULKAN_DEFINE_FUNCTION)
#undef VULKAN_DEFINE_FUNCTION



//----------------------------------------------------------------------------------------------------------------------
static HMODULE s_vulkanLibrary = nullptr;
static PFN_vkGetInstanceProcAddr s_vkGetInstanceProcAddr = nullptr;



//----------------------------------------------------------------------------------------------------------------------
bool VulkanFunctions::LoadLibraryAndGlobalFunctions()
{
	if (s_vkGetInstanceProcAddr)
	{
		return true;
	}

	s_vulkanLibrary = ::LoadLibraryA("vulkan-1.dll");
	if (!s_vulkanLibrary)
	{
		return false;
	}

	s_vkGetInstanceProcAddr = (PFN_vkGetInstanceProcAddr) ::GetProcAddress(s_vulkanLibrary, "vkGetInstanceProcAddr");
	if (!s_vkGetInstanceProcAddr)
	{
		return false;
	}

	bool allFound = true;
	#define VULKAN_LOAD_GLOBAL_FUNCTION(name)										\
		name = (PFN_##name) s_vkGetInstanceProcAddr(nullptr, #name);			\
		allFound = allFound && (name != nullptr);
	VULKAN_GLOBAL_FUNCTIONS(VULKAN_LOAD_GLOBAL_FUNCTION)
	#undef VULKAN_LOAD_GLOBAL_FUNCTION

	return allFound;
}



//----------------------------------------------------------------------------------------------------------------------
bool VulkanFunctions::LoadInstanceFunctions(VkInstance instance)
{
	bool allFound = true;
	#define VULKAN_LOAD_INSTANCE_FUNCTION(name)										\
		name = (PFN_##name) s_vkGetInstanceProcAddr(instance, #name);			\
		allFound = allFound && (name != nullptr);
	VULKAN_INSTANCE_FUNCTIONS(VULKAN_LOAD_INSTANCE_FUNCTION)
	#undef VULKAN_LOAD_INSTANCE_FUNCTION

	#define VULKAN_LOAD_OPTIONAL_INSTANCE_FUNCTION(name)							\
		name = (PFN_##name) s_vkGetInstanceProcAddr(instance, #name);
	VULKAN_OPTIONAL_INSTANCE_FUNCTIONS(VULKAN_LOAD_OPTIONAL_INSTANCE_FUNCTION)
	#undef VULKAN_LOAD_OPTIONAL_INSTANCE_FUNCTION

	return allFound;
}



//----------------------------------------------------------------------------------------------------------------------
bool VulkanFunctions::LoadDeviceFunctions(VkDevice device)
{
	bool allFound = true;
	#define VULKAN_LOAD_DEVICE_FUNCTION(name)										\
		name = (PFN_##name) vkGetDeviceProcAddr(device, #name);					\
		allFound = allFound && (name != nullptr);
	VULKAN_DEVICE_FUNCTIONS(VULKAN_LOAD_DEVICE_FUNCTION)
	#undef VULKAN_LOAD_DEVICE_FUNCTION

	return allFound;
}

#endif // RENDERER_VULKAN
