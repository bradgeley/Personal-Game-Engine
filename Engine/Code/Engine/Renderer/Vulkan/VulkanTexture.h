// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "Engine/Renderer/Texture.h"
#include "VulkanInternal.h"



//----------------------------------------------------------------------------------------------------------------------
// One image, its memory and a view of every mip, plus the layout it was last left in
struct VulkanImage
{
	VkImage					m_image			= VK_NULL_HANDLE;
	VkDeviceMemory			m_memory		= VK_NULL_HANDLE;
	VkImageView				m_view			= VK_NULL_HANDLE;
	VkFormat				m_format		= VK_FORMAT_UNDEFINED;
	VkImageAspectFlags		m_aspect		= VK_IMAGE_ASPECT_COLOR_BIT;
	VkImageLayout			m_layout		= VK_IMAGE_LAYOUT_UNDEFINED;
	VkSampleCountFlagBits	m_samples		= VK_SAMPLE_COUNT_1_BIT;
	uint32_t				m_mipLevels		= 1;
};



//----------------------------------------------------------------------------------------------------------------------
// Vulkan Texture
//
// A sampled texture (CreateFromImage), or one of a render target's own images: the color target (with a single sample
// resolve image when MSAA is on, which is what gets copied to the swapchain) or the depth buffer
//
class VulkanTexture : public Texture
{
	friend class VulkanRenderer;

public:

	VulkanTexture() = default;
	virtual ~VulkanTexture() override;

	virtual void ReleaseResources() override;
	virtual bool IsValid() const override;
	virtual bool CreateFromImage(Image const& image, bool createMipMap = true, bool isRenderTarget = false) override;
	virtual void CopyTo(Swapchain* swapchain) override; // Unused, VulkanRenderer copies to the swapchain when it presents

	bool InitAsColorTarget(IntVec2 const& dims, VkSampleCountFlagBits samples);
	bool InitAsDepthTarget(IntVec2 const& dims, VkSampleCountFlagBits samples);

	// The image a render target's contents end up in: the resolve image with MSAA, otherwise the color image
	VulkanImage& GetPresentSource();

protected:

	VulkanImage m_image;
	VulkanImage m_resolveImage; // Color targets with MSAA only
	bool m_isSampled = false;
};

#endif // RENDERER_VULKAN
