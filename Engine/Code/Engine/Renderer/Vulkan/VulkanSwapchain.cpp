// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "VulkanSwapchain.h"
#include "VulkanRenderer.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"



//----------------------------------------------------------------------------------------------------------------------
static VkSurfaceFormatKHR ChooseSurfaceFormat(VkPhysicalDevice physicalDevice, VkSurfaceKHR surface)
{
	uint32_t numFormats = 0;
	vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &numFormats, nullptr);
	std::vector<VkSurfaceFormatKHR> formats(numFormats);
	vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &numFormats, formats.data());
	ASSERT_OR_DIE(numFormats > 0, "Vulkan surface has no formats");

	// UNORM like the D3D11 swapchain, so colors come out the same. The blit to it swaps channels if it's BGRA.
	for (VkSurfaceFormatKHR const& format : formats)
	{
		if (format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR && (format.format == VK_FORMAT_R8G8B8A8_UNORM || format.format == VK_FORMAT_B8G8R8A8_UNORM))
		{
			return format;
		}
	}
	return formats[0];
}



//----------------------------------------------------------------------------------------------------------------------
static VkPresentModeKHR ChoosePresentMode(VkPhysicalDevice physicalDevice, VkSurfaceKHR surface, bool vsync)
{
	if (vsync)
	{
		return VK_PRESENT_MODE_FIFO_KHR; // Always supported
	}

	uint32_t numModes = 0;
	vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &numModes, nullptr);
	std::vector<VkPresentModeKHR> modes(numModes);
	vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &numModes, modes.data());

	// Like D3D11's flip-discard Present(0) without the tearing flag: doesn't wait for the monitor, and doesn't tear.
	// Mailbox does that. Immediate also doesn't wait, but tears, so it's only used if mailbox isn't there.
	bool hasMailbox = false;
	bool hasImmediate = false;
	for (VkPresentModeKHR mode : modes)
	{
		hasMailbox = hasMailbox || (mode == VK_PRESENT_MODE_MAILBOX_KHR);
		hasImmediate = hasImmediate || (mode == VK_PRESENT_MODE_IMMEDIATE_KHR);
	}
	if (hasMailbox)
	{
		return VK_PRESENT_MODE_MAILBOX_KHR;
	}
	if (hasImmediate)
	{
		return VK_PRESENT_MODE_IMMEDIATE_KHR;
	}
	return VK_PRESENT_MODE_FIFO_KHR;
}



//----------------------------------------------------------------------------------------------------------------------
VulkanSwapchain::~VulkanSwapchain()
{
	ReleaseResources();
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanSwapchain::ReleaseResources()
{
	VulkanRenderer* renderer = VulkanRenderer::Get();
	if (!renderer || !renderer->GetDevice())
	{
		return;
	}

	vkDeviceWaitIdle(renderer->GetDevice());
	DestroySwapchainOnly();

	if (m_surface != VK_NULL_HANDLE)
	{
		vkDestroySurfaceKHR(renderer->GetInstance(), m_surface, nullptr);
		m_surface = VK_NULL_HANDLE;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanSwapchain::Present()
{
	// VulkanRenderer::Present acquires, blits and presents in one go
}



//----------------------------------------------------------------------------------------------------------------------
bool VulkanSwapchain::IsUsable() const
{
	return m_swapchain != VK_NULL_HANDLE && m_extent.width > 0 && m_extent.height > 0;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanSwapchain::Recreate(IntVec2 const& dims, bool vsync)
{
	VulkanRenderer* renderer = VulkanRenderer::Get();
	VkDevice device = renderer->GetDevice();
	VkPhysicalDevice physicalDevice = renderer->GetPhysicalDevice();

	vkDeviceWaitIdle(device);

	m_requestedDims = dims;
	m_vsync = vsync;
	m_needsRecreate = false;

	VkSurfaceCapabilitiesKHR capabilities = {};
	VK_CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, m_surface, &capabilities), "Failed to get surface capabilities");

	VkExtent2D extent = capabilities.currentExtent;
	if (extent.width == UINT32_MAX)
	{
		// The surface lets us choose
		extent.width = (uint32_t) (dims.x > 0 ? dims.x : 0);
		extent.height = (uint32_t) (dims.y > 0 ? dims.y : 0);
	}

	VkSwapchainKHR oldSwapchain = m_swapchain;
	if (extent.width == 0 || extent.height == 0)
	{
		// Minimized: nothing to show until the window comes back
		DestroySwapchainOnly();
		return;
	}

	VkSurfaceFormatKHR const surfaceFormat = ChooseSurfaceFormat(physicalDevice, m_surface);
	m_presentMode = ChoosePresentMode(physicalDevice, m_surface, vsync);

	// 3, like the D3D11 swapchain: with 2, present waits for the monitor's refresh even without vsync
	uint32_t numImages = capabilities.minImageCount + 1;
	if (numImages < 3)
	{
		numImages = 3;
	}
	if (capabilities.maxImageCount > 0 && numImages > capabilities.maxImageCount)
	{
		numImages = capabilities.maxImageCount;
	}

	VkSwapchainCreateInfoKHR createInfo = { VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR };
	createInfo.surface = m_surface;
	createInfo.minImageCount = numImages;
	createInfo.imageFormat = surfaceFormat.format;
	createInfo.imageColorSpace = surfaceFormat.colorSpace;
	createInfo.imageExtent = extent;
	createInfo.imageArrayLayers = 1;
	createInfo.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
	createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
	createInfo.preTransform = capabilities.currentTransform;
	createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
	createInfo.presentMode = m_presentMode;
	createInfo.clipped = VK_TRUE;
	createInfo.oldSwapchain = oldSwapchain;

	VkSwapchainKHR newSwapchain = VK_NULL_HANDLE;
	VK_CHECK(vkCreateSwapchainKHR(device, &createInfo, nullptr, &newSwapchain), "Failed to create Vulkan swapchain");

	DestroySwapchainOnly(); // The old one, now that it's been handed over
	m_swapchain = newSwapchain;
	m_format = surfaceFormat.format;
	m_extent = extent;

	uint32_t numSwapchainImages = 0;
	vkGetSwapchainImagesKHR(device, m_swapchain, &numSwapchainImages, nullptr);
	m_images.resize(numSwapchainImages);
	vkGetSwapchainImagesKHR(device, m_swapchain, &numSwapchainImages, m_images.data());
	m_imageLayouts.assign(numSwapchainImages, VK_IMAGE_LAYOUT_UNDEFINED);

	VkSemaphoreCreateInfo semaphoreInfo = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
	m_renderFinished.resize(numSwapchainImages, VK_NULL_HANDLE);
	for (VkSemaphore& semaphore : m_renderFinished)
	{
		VK_CHECK(vkCreateSemaphore(device, &semaphoreInfo, nullptr, &semaphore), "Failed to create present semaphore");
	}
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanSwapchain::DestroySwapchainOnly()
{
	VulkanRenderer* renderer = VulkanRenderer::Get();
	VkDevice device = renderer->GetDevice();

	for (VkSemaphore semaphore : m_renderFinished)
	{
		vkDestroySemaphore(device, semaphore, nullptr);
	}
	m_renderFinished.clear();
	m_images.clear();
	m_imageLayouts.clear();

	if (m_swapchain != VK_NULL_HANDLE)
	{
		vkDestroySwapchainKHR(device, m_swapchain, nullptr);
		m_swapchain = VK_NULL_HANDLE;
	}
	m_extent = { 0, 0 };
}

#endif // RENDERER_VULKAN
