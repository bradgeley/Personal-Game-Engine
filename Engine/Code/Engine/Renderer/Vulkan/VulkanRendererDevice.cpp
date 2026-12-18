// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "VulkanRenderer.h"
#include "Engine/Core/CrashLog.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include <string>
#include <vector>
#include <cstring>



//----------------------------------------------------------------------------------------------------------------------
static char const* const s_validationLayerName = "VK_LAYER_KHRONOS_validation";



//----------------------------------------------------------------------------------------------------------------------
static void* LoadDxcCreateInstance()
{
	HMODULE module = ::LoadLibraryA("dxcompiler.dll");
	if (!module)
	{
		char sdkPath[MAX_PATH] = {};
		DWORD length = ::GetEnvironmentVariableA("VULKAN_SDK", sdkPath, MAX_PATH);
		if (length > 0 && length < MAX_PATH)
		{
			std::string dllPath = StringUtils::StringF("%s\\Bin\\dxcompiler.dll", sdkPath);
			module = ::LoadLibraryA(dllPath.c_str());
		}
	}

	if (!module)
	{
		return nullptr;
	}

	return reinterpret_cast<void*>(::GetProcAddress(module, "DxcCreateInstance"));
}



//----------------------------------------------------------------------------------------------------------------------
static bool HasExtension(std::vector<VkExtensionProperties> const& extensions, char const* name)
{
	for (size_t extensionIndex = 0; extensionIndex < extensions.size(); ++extensionIndex)
	{
		VkExtensionProperties const& extension = extensions[extensionIndex];
		if (strcmp(extension.extensionName, name) == 0)
		{
			return true;
		}
	}

	return false;
}



#if defined(_DEBUG) // Only validation setup uses these two
//----------------------------------------------------------------------------------------------------------------------
static bool HasInstanceLayer(char const* name)
{
	uint32_t count = 0;
	VkResult result = vkEnumerateInstanceLayerProperties(&count, nullptr);
	if (result != VK_SUCCESS || count == 0)
	{
		return false;
	}

	std::vector<VkLayerProperties> layers(count);
	vkEnumerateInstanceLayerProperties(&count, layers.data());
	for (size_t layerIndex = 0; layerIndex < layers.size(); ++layerIndex)
	{
		VkLayerProperties const& layer = layers[layerIndex];
		if (strcmp(layer.layerName, name) == 0)
		{
			return true;
		}
	}

	return false;
}



//----------------------------------------------------------------------------------------------------------------------
static std::vector<VkExtensionProperties> GetInstanceExtensions()
{
	std::vector<VkExtensionProperties> extensions;
	uint32_t count = 0;
	if (vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr) == VK_SUCCESS)
	{
		extensions.resize(count);
		vkEnumerateInstanceExtensionProperties(nullptr, &count, extensions.data());
	}

	return extensions;
}
#endif // _DEBUG



//----------------------------------------------------------------------------------------------------------------------
static std::vector<VkExtensionProperties> GetDeviceExtensions(VkPhysicalDevice physicalDevice)
{
	std::vector<VkExtensionProperties> extensions;
	uint32_t count = 0;
	if (vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &count, nullptr) == VK_SUCCESS)
	{
		extensions.resize(count);
		vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &count, extensions.data());
	}

	return extensions;
}



//----------------------------------------------------------------------------------------------------------------------
static VkResult CreateVulkanInstance(bool enableValidation, bool enableDebugUtils, VkInstance& out_instance)
{
	VkApplicationInfo appInfo = {};
	appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	appInfo.pApplicationName = "Personal Game Engine";
	appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
	appInfo.pEngineName = "Personal Game Engine";
	appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
	appInfo.apiVersion = VK_API_VERSION_1_3;

	std::vector<char const*> extensions;
	extensions.push_back(VK_KHR_SURFACE_EXTENSION_NAME);
	extensions.push_back(VK_KHR_WIN32_SURFACE_EXTENSION_NAME);
	if (enableDebugUtils)
	{
		extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
	}

	char const* layers[] = { s_validationLayerName };

	VkInstanceCreateInfo createInfo = {};
	createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
	createInfo.pApplicationInfo = &appInfo;
	createInfo.enabledExtensionCount = (uint32_t) extensions.size();
	createInfo.ppEnabledExtensionNames = extensions.data();
	createInfo.enabledLayerCount = enableValidation ? 1u : 0u;
	createInfo.ppEnabledLayerNames = layers;

	return vkCreateInstance(&createInfo, nullptr, &out_instance);
}



//----------------------------------------------------------------------------------------------------------------------
static bool FindGraphicsPresentQueueFamily(VkPhysicalDevice physicalDevice, uint32_t& out_family)
{
	uint32_t count = 0;
	vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &count, nullptr);
	std::vector<VkQueueFamilyProperties> families(count);
	vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &count, families.data());

	for (uint32_t familyIndex = 0; familyIndex < count; ++familyIndex)
	{
		VkQueueFamilyProperties const& family = families[familyIndex];
		if ((family.queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0)
		{
			continue;
		}

		if (vkGetPhysicalDeviceWin32PresentationSupportKHR(physicalDevice, familyIndex) != VK_FALSE)
		{
			out_family = familyIndex;
			return true;
		}
	}

	return false;
}



//----------------------------------------------------------------------------------------------------------------------
static bool IsPhysicalDeviceSuitable(VkPhysicalDevice physicalDevice, uint32_t& out_family)
{
	VkPhysicalDeviceProperties properties = {};
	vkGetPhysicalDeviceProperties(physicalDevice, &properties);
	if (properties.apiVersion < VK_API_VERSION_1_3)
	{
		return false;
	}

	std::vector<VkExtensionProperties> deviceExtensions = GetDeviceExtensions(physicalDevice);
	if (!HasExtension(deviceExtensions, VK_KHR_SWAPCHAIN_EXTENSION_NAME))
	{
		return false;
	}

	if (!HasExtension(deviceExtensions, VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME))
	{
		return false;
	}

	VkPhysicalDeviceVulkan13Features features13 = {};
	features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;

	VkPhysicalDeviceFeatures2 features2 = {};
	features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
	features2.pNext = &features13;
	vkGetPhysicalDeviceFeatures2(physicalDevice, &features2);

	if (features13.dynamicRendering == VK_FALSE || features13.synchronization2 == VK_FALSE)
	{
		return false;
	}

	return FindGraphicsPresentQueueFamily(physicalDevice, out_family);
}



//----------------------------------------------------------------------------------------------------------------------
// Prefers a suitable discrete GPU, otherwise takes the first suitable one
static VkPhysicalDevice PickPhysicalDevice(VkInstance instance, uint32_t& out_family)
{
	uint32_t count = 0;
	vkEnumeratePhysicalDevices(instance, &count, nullptr);
	std::vector<VkPhysicalDevice> physicalDevices(count);
	vkEnumeratePhysicalDevices(instance, &count, physicalDevices.data());

	VkPhysicalDevice discreteDevice = VK_NULL_HANDLE;
	uint32_t discreteFamily = 0;
	VkPhysicalDevice firstDevice = VK_NULL_HANDLE;
	uint32_t firstFamily = 0;

	for (size_t deviceIndex = 0; deviceIndex < physicalDevices.size(); ++deviceIndex)
	{
		VkPhysicalDevice physicalDevice = physicalDevices[deviceIndex];
		uint32_t family = 0;
		if (!IsPhysicalDeviceSuitable(physicalDevice, family))
		{
			continue;
		}

		if (firstDevice == VK_NULL_HANDLE)
		{
			firstDevice = physicalDevice;
			firstFamily = family;
		}

		VkPhysicalDeviceProperties properties = {};
		vkGetPhysicalDeviceProperties(physicalDevice, &properties);
		if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU && discreteDevice == VK_NULL_HANDLE)
		{
			discreteDevice = physicalDevice;
			discreteFamily = family;
		}
	}

	if (discreteDevice != VK_NULL_HANDLE)
	{
		out_family = discreteFamily;
		return discreteDevice;
	}

	if (firstDevice != VK_NULL_HANDLE)
	{
		out_family = firstFamily;
		return firstDevice;
	}

	return VK_NULL_HANDLE;
}



//----------------------------------------------------------------------------------------------------------------------
// Returns why this machine can't run the Vulkan renderer, or nullptr if it can
//
static char const* QueryVulkanUnsupportedReason()
{
	if (!VulkanFunctions::LoadLibraryAndGlobalFunctions())
	{
		return "vulkan-1.dll is missing, no Vulkan driver is installed";
	}

	if (!VulkanRenderer::GetDxcCreateInstanceFunction())
	{
		return "dxcompiler.dll was not found next to the exe or in %VULKAN_SDK%\\Bin";
	}

	uint32_t apiVersion = 0;
	if (vkEnumerateInstanceVersion(&apiVersion) != VK_SUCCESS || apiVersion < VK_API_VERSION_1_3)
	{
		return "the Vulkan driver is older than 1.3";
	}

	VkInstance tempInstance = VK_NULL_HANDLE;
	if (CreateVulkanInstance(false, false, tempInstance) != VK_SUCCESS)
	{
		return "creating a Vulkan instance failed";
	}

	if (!VulkanFunctions::LoadInstanceFunctions(tempInstance))
	{
		vkDestroyInstance(tempInstance, nullptr);
		return "loading the Vulkan instance functions failed";
	}

	uint32_t family = 0;
	VkPhysicalDevice physicalDevice = PickPhysicalDevice(tempInstance, family);
	vkDestroyInstance(tempInstance, nullptr);

	if (physicalDevice == VK_NULL_HANDLE)
	{
		return "no GPU supports Vulkan 1.3 with swapchain and push descriptors";
	}
	return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
void* VulkanRenderer::GetDxcCreateInstanceFunction()
{
	static void* s_function = LoadDxcCreateInstance();
	return s_function;
}



//----------------------------------------------------------------------------------------------------------------------
char const* VulkanRenderer::GetUnsupportedReason()
{
	static char const* s_reason = QueryVulkanUnsupportedReason(); // Checked once, the first time anything asks
	return s_reason;
}



//----------------------------------------------------------------------------------------------------------------------
bool VulkanRenderer::IsSupported()
{
	return GetUnsupportedReason() == nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::CreateDebugLayer()
{
	ASSERT_OR_DIE(VulkanFunctions::LoadLibraryAndGlobalFunctions(), "Failed to load vulkan-1.dll");

	bool enableValidation = false;
	bool enableDebugUtils = false;
	#if defined(_DEBUG)
		enableValidation = HasInstanceLayer(s_validationLayerName);
		enableDebugUtils = HasExtension(GetInstanceExtensions(), VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
	#endif

	VK_CHECK(CreateVulkanInstance(enableValidation, enableDebugUtils, m_instance), "Failed to create Vulkan instance");
	ASSERT_OR_DIE(VulkanFunctions::LoadInstanceFunctions(m_instance), "Failed to load Vulkan instance functions");

	if (enableDebugUtils && vkCreateDebugUtilsMessengerEXT)
	{
		VkDebugUtilsMessengerCreateInfoEXT messengerInfo = {};
		messengerInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
		messengerInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
		messengerInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
		messengerInfo.pfnUserCallback = &VulkanRenderer::OnDebugMessage;
		messengerInfo.pUserData = this;
		VK_CHECK(vkCreateDebugUtilsMessengerEXT(m_instance, &messengerInfo, nullptr, &m_debugMessenger), "Failed to create debug messenger");
	}

	#if defined(_DEBUG)
		CrashLog::AddCallback(&VulkanRenderer::WriteDebugMessagesOnCrash, this);
	#endif
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::DestroyDebugLayer()
{
	LogDebugMessages();

	#if defined(_DEBUG)
		CrashLog::RemoveCallback(&VulkanRenderer::WriteDebugMessagesOnCrash, this);
	#endif

	if (m_debugMessenger != VK_NULL_HANDLE && vkDestroyDebugUtilsMessengerEXT)
	{
		vkDestroyDebugUtilsMessengerEXT(m_instance, m_debugMessenger, nullptr);
		m_debugMessenger = VK_NULL_HANDLE;
	}

	if (m_instance != VK_NULL_HANDLE)
	{
		vkDestroyInstance(m_instance, nullptr);
		m_instance = VK_NULL_HANDLE;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::PickPhysicalDeviceAndCreateLogicalDevice()
{
	m_physicalDevice = PickPhysicalDevice(m_instance, m_queueFamily);
	ASSERT_OR_DIE(m_physicalDevice != VK_NULL_HANDLE, "No Vulkan 1.3 GPU with swapchain and push descriptor support");

	vkGetPhysicalDeviceProperties(m_physicalDevice, &m_physicalDeviceProperties);
	vkGetPhysicalDeviceMemoryProperties(m_physicalDevice, &m_memoryProperties);

	VkPhysicalDeviceFeatures supportedFeatures = {};
	vkGetPhysicalDeviceFeatures(m_physicalDevice, &supportedFeatures);
	m_supportsWireframe = (supportedFeatures.fillModeNonSolid != VK_FALSE);
	m_supportsAnisotropy = (supportedFeatures.samplerAnisotropy != VK_FALSE);

	uint32_t familyCount = 0;
	vkGetPhysicalDeviceQueueFamilyProperties(m_physicalDevice, &familyCount, nullptr);
	std::vector<VkQueueFamilyProperties> families(familyCount);
	vkGetPhysicalDeviceQueueFamilyProperties(m_physicalDevice, &familyCount, families.data());
	ASSERT_OR_DIE(m_queueFamily < familyCount, "Picked Vulkan queue family does not exist");

	VkQueueFamilyProperties const& queueFamily = families[m_queueFamily];
	m_supportsTimestamps = (queueFamily.timestampValidBits > 0) && (m_physicalDeviceProperties.limits.timestampPeriod > 0.f);

	VkDeviceSize minUniformOffsetAlignment = m_physicalDeviceProperties.limits.minUniformBufferOffsetAlignment;
	m_uploadAlignment = (minUniformOffsetAlignment > 256) ? minUniformOffsetAlignment : 256;

	float queuePriority = 1.f;
	VkDeviceQueueCreateInfo queueInfo = {};
	queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
	queueInfo.queueFamilyIndex = m_queueFamily;
	queueInfo.queueCount = 1;
	queueInfo.pQueuePriorities = &queuePriority;

	VkPhysicalDeviceVulkan13Features features13 = {};
	features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
	features13.dynamicRendering = VK_TRUE;
	features13.synchronization2 = VK_TRUE;
	features13.shaderDemoteToHelperInvocation = VK_TRUE; // DXC turns discard/clip into demote for Vulkan 1.3; required in 1.3

	VkPhysicalDeviceFeatures2 features2 = {};
	features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
	features2.pNext = &features13;
	features2.features.fillModeNonSolid = m_supportsWireframe ? VK_TRUE : VK_FALSE;
	features2.features.samplerAnisotropy = m_supportsAnisotropy ? VK_TRUE : VK_FALSE;

	char const* deviceExtensions[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME, VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME };

	VkDeviceCreateInfo createInfo = {};
	createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
	createInfo.pNext = &features2;
	createInfo.queueCreateInfoCount = 1;
	createInfo.pQueueCreateInfos = &queueInfo;
	createInfo.enabledExtensionCount = (uint32_t) (sizeof(deviceExtensions) / sizeof(deviceExtensions[0]));
	createInfo.ppEnabledExtensionNames = deviceExtensions;
	createInfo.pEnabledFeatures = nullptr;

	VK_CHECK(vkCreateDevice(m_physicalDevice, &createInfo, nullptr, &m_device), "Failed to create Vulkan device");
	ASSERT_OR_DIE(VulkanFunctions::LoadDeviceFunctions(m_device), "Failed to load Vulkan device functions");
	vkGetDeviceQueue(m_device, m_queueFamily, 0, &m_queue);

	DevConsoleUtils::LogSuccess("Vulkan renderer: %s", m_physicalDeviceProperties.deviceName);
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::SetObjectName(VkObjectType type, uint64_t handle, char const* name) const
{
	if (!vkSetDebugUtilsObjectNameEXT || m_device == VK_NULL_HANDLE || handle == 0)
	{
		return;
	}

	if (!name || name[0] == '\0')
	{
		return;
	}

	VkDebugUtilsObjectNameInfoEXT nameInfo = {};
	nameInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
	nameInfo.objectType = type;
	nameInfo.objectHandle = handle;
	nameInfo.pObjectName = name;
	vkSetDebugUtilsObjectNameEXT(m_device, &nameInfo);
}



//----------------------------------------------------------------------------------------------------------------------
VkBool32 VKAPI_CALL VulkanRenderer::OnDebugMessage(VkDebugUtilsMessageSeverityFlagBitsEXT severity, VkDebugUtilsMessageTypeFlagsEXT types, VkDebugUtilsMessengerCallbackDataEXT const* callbackData, void* userData)
{
	(void) types;

	VulkanRenderer* renderer = static_cast<VulkanRenderer*>(userData);
	if (!renderer)
	{
		return VK_FALSE;
	}

	VulkanDebugMessage message;
	message.m_isError = (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0;
	message.m_text = StringUtils::StringF("Vulkan %s: %s", message.m_isError ? "ERROR" : "WARNING", callbackData->pMessage);

	std::lock_guard<std::mutex> lock(renderer->m_debugMessagesMutex);
	renderer->m_debugMessages.push_back(message);
	return VK_FALSE;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::LogDebugMessages()
{
	std::vector<VulkanDebugMessage> messages;
	{
		std::lock_guard<std::mutex> lock(m_debugMessagesMutex);
		messages.swap(m_debugMessages);
	}

	for (size_t messageIndex = 0; messageIndex < messages.size(); ++messageIndex)
	{
		VulkanDebugMessage const& message = messages[messageIndex];
		if (message.m_isError)
		{
			DevConsoleUtils::LogError(message.m_text.c_str());
		}
		else
		{
			DevConsoleUtils::LogWarning(message.m_text.c_str());
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::WriteDebugMessagesOnCrash(void* renderer)
{
	VulkanRenderer* vulkanRenderer = static_cast<VulkanRenderer*>(renderer);

	// The crash may come from a thread that is holding the lock, so don't wait for it
	std::unique_lock lock(vulkanRenderer->m_debugMessagesMutex, std::try_to_lock);
	if (!lock.owns_lock())
	{
		return;
	}

	for (size_t messageIndex = 0; messageIndex < vulkanRenderer->m_debugMessages.size(); ++messageIndex)
	{
		VulkanDebugMessage const& message = vulkanRenderer->m_debugMessages[messageIndex];
		CrashLog::WriteLine(message.m_text.c_str());
	}
}

#endif // RENDERER_VULKAN
