// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "Engine/Renderer/Swapchain.h"
#include "Engine/Math/IntVec2.h"
#include "VulkanInternal.h"
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// Vulkan Swapchain
//
// The window's surface and the images it shows. The game never draws into these directly: VulkanRenderer blits the
// render target's own color image into one when it presents, like D3D11's resolve into the DXGI backbuffer.
//
class VulkanSwapchain : public Swapchain
{
	friend class VulkanRenderer;

protected:

	VulkanSwapchain() = default;
	VulkanSwapchain(VulkanSwapchain const& copy) = delete;
	virtual ~VulkanSwapchain() override;

public:

	virtual void ReleaseResources() override;
	virtual void Present() override; // Unused, VulkanRenderer presents

	bool IsUsable() const; // False while minimized (zero size) or before it's been created

protected:

	// Makes or remakes the swapchain at the size of the surface (or dims if the surface lets us pick)
	void Recreate(IntVec2 const& dims, bool vsync);
	void DestroySwapchainOnly();

protected:

	VkSurfaceKHR				m_surface			= VK_NULL_HANDLE;
	VkSwapchainKHR				m_swapchain			= VK_NULL_HANDLE;
	VkFormat					m_format			= VK_FORMAT_UNDEFINED;
	VkExtent2D					m_extent			= { 0, 0 };
	VkPresentModeKHR			m_presentMode		= VK_PRESENT_MODE_FIFO_KHR;
	bool						m_vsync				= false;
	bool						m_needsRecreate		= false;
	IntVec2						m_requestedDims;
	std::vector<VkImage>		m_images;
	std::vector<VkImageLayout>	m_imageLayouts;
	std::vector<VkSemaphore>	m_renderFinished;	// One per image, so a semaphore is never reused while its present is pending
};

#endif // RENDERER_VULKAN
