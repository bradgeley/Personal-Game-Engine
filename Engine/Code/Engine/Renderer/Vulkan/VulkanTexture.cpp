// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "VulkanTexture.h"
#include "VulkanRenderer.h"
#include "Engine/Assets/Image.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Renderer/Rgba8.h"



//----------------------------------------------------------------------------------------------------------------------
VulkanTexture::~VulkanTexture()
{
	ReleaseResources();
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanTexture::ReleaseResources()
{
	VulkanRenderer* renderer = VulkanRenderer::Get();
	if (renderer)
	{
		renderer->DeferReleaseImage(m_image);
		renderer->DeferReleaseImage(m_resolveImage);
	}
	m_image = VulkanImage();
	m_resolveImage = VulkanImage();
	m_isSampled = false;
}



//----------------------------------------------------------------------------------------------------------------------
bool VulkanTexture::IsValid() const
{
	return m_image.m_image != VK_NULL_HANDLE;
}



//----------------------------------------------------------------------------------------------------------------------
bool VulkanTexture::CreateFromImage(Image const& image, bool createMipMap /*= true*/, bool isRenderTarget /*= false*/)
{
	ReleaseResources();

	VulkanRenderer* renderer = VulkanRenderer::Get();
	ASSERT_OR_DIE(renderer, "VulkanTexture used without a Vulkan renderer");

	Grid<Rgba8> const& pixels = image.GetPixels();
	m_dimensions = pixels.GetDimensions();
	ASSERT_OR_DIE(m_dimensions.x > 0 && m_dimensions.y > 0, "VulkanTexture::CreateFromImage - empty image");

	// Same count as D3D11Texture: halve the smaller side down to 1, plus the full-size level
	uint32_t mipLevels = 1;
	if (createMipMap)
	{
		int smallerOfXandY = m_dimensions.x < m_dimensions.y ? m_dimensions.x : m_dimensions.y;
		while (smallerOfXandY > 1)
		{
			smallerOfXandY /= 2;
			++mipLevels;
		}
	}

	VkImageUsageFlags usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
	if (isRenderTarget)
	{
		usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
	}

	m_image = renderer->CreateImage(m_dimensions, VULKAN_COLOR_TARGET_FORMAT, usage, VK_SAMPLE_COUNT_1_BIT, mipLevels, VK_IMAGE_ASPECT_COLOR_BIT);
	size_t const numBytes = sizeof(Rgba8) * (size_t) m_dimensions.x * (size_t) m_dimensions.y;
	renderer->UploadTexturePixels(m_image, pixels.GetRawData(), numBytes, m_dimensions);
	renderer->SetObjectName(VK_OBJECT_TYPE_IMAGE, (uint64_t) m_image.m_image, image.GetName().ToCStr());

	m_isSampled = true;
	return IsValid();
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanTexture::CopyTo(Swapchain*)
{
	// VulkanRenderer::Present blits GetPresentSource() into the acquired swapchain image itself
}



//----------------------------------------------------------------------------------------------------------------------
bool VulkanTexture::InitAsColorTarget(IntVec2 const& dims, VkSampleCountFlagBits samples)
{
	ReleaseResources();

	VulkanRenderer* renderer = VulkanRenderer::Get();
	m_dimensions = dims;

	VkImageUsageFlags const singleSampleUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
	if (samples == VK_SAMPLE_COUNT_1_BIT)
	{
		m_image = renderer->CreateImage(dims, VULKAN_COLOR_TARGET_FORMAT, singleSampleUsage, samples, 1, VK_IMAGE_ASPECT_COLOR_BIT);
	}
	else
	{
		VkImageUsageFlags const msaaUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
		m_image = renderer->CreateImage(dims, VULKAN_COLOR_TARGET_FORMAT, msaaUsage, samples, 1, VK_IMAGE_ASPECT_COLOR_BIT);
		m_resolveImage = renderer->CreateImage(dims, VULKAN_COLOR_TARGET_FORMAT, singleSampleUsage, VK_SAMPLE_COUNT_1_BIT, 1, VK_IMAGE_ASPECT_COLOR_BIT);
		renderer->SetObjectName(VK_OBJECT_TYPE_IMAGE, (uint64_t) m_resolveImage.m_image, "Backbuffer (MSAA resolve)");
	}
	renderer->SetObjectName(VK_OBJECT_TYPE_IMAGE, (uint64_t) m_image.m_image, "Backbuffer");

	return IsValid();
}



//----------------------------------------------------------------------------------------------------------------------
bool VulkanTexture::InitAsDepthTarget(IntVec2 const& dims, VkSampleCountFlagBits samples)
{
	ReleaseResources();

	VulkanRenderer* renderer = VulkanRenderer::Get();
	m_dimensions = dims;
	m_image = renderer->CreateImage(dims, VULKAN_DEPTH_TARGET_FORMAT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, samples, 1, VK_IMAGE_ASPECT_DEPTH_BIT);
	renderer->SetObjectName(VK_OBJECT_TYPE_IMAGE, (uint64_t) m_image.m_image, "Depth Buffer");

	return IsValid();
}



//----------------------------------------------------------------------------------------------------------------------
VulkanImage& VulkanTexture::GetPresentSource()
{
	if (m_resolveImage.m_image != VK_NULL_HANDLE)
	{
		return m_resolveImage;
	}
	return m_image;
}

#endif // RENDERER_VULKAN
