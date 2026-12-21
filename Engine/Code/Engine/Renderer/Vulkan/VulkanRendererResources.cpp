// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "VulkanRenderer.h"
#include "VulkanConstantBuffer.h"
#include "VulkanInstanceBuffer.h"
#include "VulkanShader.h"
#include "VulkanSwapchain.h"
#include "VulkanTexture.h"
#include "VulkanVertexBuffer.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include <cstring>



//----------------------------------------------------------------------------------------------------------------------
static VkDeviceSize AlignUpDeviceSize(VkDeviceSize value, VkDeviceSize alignment)
{
	return ((value + alignment - 1) / alignment) * alignment;
}



//----------------------------------------------------------------------------------------------------------------------
static int GetMipDimension(int dim, uint32_t mip)
{
	int mipDim = dim >> mip;
	if (mipDim < 1)
	{
		mipDim = 1;
	}
	return mipDim;
}



//----------------------------------------------------------------------------------------------------------------------
static void GetVkSamplerFilterModes(SamplerFilter filter, VkFilter& out_filter, VkSamplerMipmapMode& out_mipmapMode, float& out_maxAnisotropy)
{
	out_maxAnisotropy = 0.f;
	switch (filter)
	{
	case SamplerFilter::Point:
		out_filter = VK_FILTER_NEAREST;
		out_mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
		return;

	case SamplerFilter::Bilinear:
		out_filter = VK_FILTER_LINEAR;
		out_mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
		return;

	case SamplerFilter::Trilinear:
		out_filter = VK_FILTER_LINEAR;
		out_mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
		return;

	case SamplerFilter::Anisotropic_2:
		out_filter = VK_FILTER_LINEAR;
		out_mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
		out_maxAnisotropy = 2.f;
		return;

	case SamplerFilter::Anisotropic_4:
		out_filter = VK_FILTER_LINEAR;
		out_mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
		out_maxAnisotropy = 4.f;
		return;

	case SamplerFilter::Anisotropic_8:
		out_filter = VK_FILTER_LINEAR;
		out_mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
		out_maxAnisotropy = 8.f;
		return;

	case SamplerFilter::Anisotropic_16:
		out_filter = VK_FILTER_LINEAR;
		out_mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
		out_maxAnisotropy = 16.f;
		return;

	default:
		break;
	}
	ERROR_AND_DIE("SamplerFilter not supported.")
}



//----------------------------------------------------------------------------------------------------------------------
static VkSamplerAddressMode GetVkSamplerAddressMode(SamplerAddressMode addressMode)
{
	if (addressMode == SamplerAddressMode::Wrap)
	{
		return VK_SAMPLER_ADDRESS_MODE_REPEAT;
	}
	return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
}



//----------------------------------------------------------------------------------------------------------------------
VkInstance VulkanRenderer::GetInstance() const
{
	return m_instance;
}



//----------------------------------------------------------------------------------------------------------------------
VkDevice VulkanRenderer::GetDevice() const
{
	return m_device;
}



//----------------------------------------------------------------------------------------------------------------------
VkPhysicalDevice VulkanRenderer::GetPhysicalDevice() const
{
	return m_physicalDevice;
}



//----------------------------------------------------------------------------------------------------------------------
uint64_t VulkanRenderer::GetFrameSerial() const
{
	return m_frameSerial;
}



//----------------------------------------------------------------------------------------------------------------------
VulkanRenderer* VulkanRenderer::Get()
{
	return dynamic_cast<VulkanRenderer*>(g_renderer);
}



//----------------------------------------------------------------------------------------------------------------------
// Only the frame that wrote to the ring may read it. A later frame can't: when the frame after that starts, it only waits
// for the writing frame to finish before reusing its ring, while the later frame may still be reading it on the GPU.
bool VulkanRenderer::IsUploadMemoryFromThisFrame(uint64_t frameSerial) const
{
	return frameSerial == m_frameSerial;
}



//----------------------------------------------------------------------------------------------------------------------
uint32_t VulkanRenderer::FindMemoryType(uint32_t typeBits, VkMemoryPropertyFlags properties) const
{
	for (uint32_t memoryTypeIndex = 0; memoryTypeIndex < m_memoryProperties.memoryTypeCount; ++memoryTypeIndex)
	{
		bool const isTypeAllowed = (typeBits & (1u << memoryTypeIndex)) != 0;
		VkMemoryType const memoryType = m_memoryProperties.memoryTypes[memoryTypeIndex];
		bool const hasProperties = (memoryType.propertyFlags & properties) == properties;
		if (isTypeAllowed && hasProperties)
		{
			return memoryTypeIndex;
		}
	}
	ERROR_AND_DIE("Failed to find a suitable Vulkan memory type.")
}



//----------------------------------------------------------------------------------------------------------------------
VulkanBufferAllocation VulkanRenderer::CreateBuffer(size_t numBytes, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties)
{
	VulkanBufferAllocation allocation;

	VkBufferCreateInfo bufferInfo = {};
	bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	bufferInfo.size = (VkDeviceSize) numBytes;
	bufferInfo.usage = usage;
	bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	VK_CHECK(vkCreateBuffer(m_device, &bufferInfo, nullptr, &allocation.m_buffer), "Failed to create buffer");

	VkMemoryRequirements requirements = {};
	vkGetBufferMemoryRequirements(m_device, allocation.m_buffer, &requirements);

	VkMemoryAllocateInfo allocInfo = {};
	allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	allocInfo.allocationSize = requirements.size;
	allocInfo.memoryTypeIndex = FindMemoryType(requirements.memoryTypeBits, properties);
	VK_CHECK(vkAllocateMemory(m_device, &allocInfo, nullptr, &allocation.m_memory), "Failed to allocate buffer memory");

	VK_CHECK(vkBindBufferMemory(m_device, allocation.m_buffer, allocation.m_memory, 0), "Failed to bind buffer memory");

	if ((properties & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) != 0)
	{
		void* mapped = nullptr;
		VK_CHECK(vkMapMemory(m_device, allocation.m_memory, 0, requirements.size, 0, &mapped), "Failed to map buffer memory");
		allocation.m_mapped = (uint8_t*) mapped;
	}

	allocation.m_size = (VkDeviceSize) numBytes;
	return allocation;
}



//----------------------------------------------------------------------------------------------------------------------
VulkanBufferAllocation VulkanRenderer::CreateHostVisibleBuffer(size_t numBytes, VkBufferUsageFlags usage)
{
	if (usage == 0)
	{
		usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
	}
	return CreateBuffer(numBytes, usage, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
}



//----------------------------------------------------------------------------------------------------------------------
VulkanBufferSlice VulkanRenderer::AllocateUploadMemory(size_t numBytes, uint8_t*& out_mapped)
{
	EnsureFrameStarted();
	VulkanFrame& frame = GetCurrentFrame();

	VkDeviceSize const size = (VkDeviceSize) numBytes;
	VkDeviceSize alignedOffset = 0;
	VulkanRingChunk* chunk = nullptr;
	for (size_t chunkIndex = 0; chunkIndex < frame.m_ringChunks.size(); ++chunkIndex)
	{
		VulkanRingChunk& candidate = frame.m_ringChunks[chunkIndex];
		VkDeviceSize const candidateOffset = AlignUpDeviceSize(candidate.m_used, m_uploadAlignment);
		if (candidateOffset + size <= candidate.m_allocation.m_size)
		{
			chunk = &candidate;
			alignedOffset = candidateOffset;
			break;
		}
	}

	if (chunk == nullptr)
	{
		VkDeviceSize chunkSize = RING_CHUNK_SIZE;
		if (size > chunkSize)
		{
			chunkSize = size;
		}

		VulkanRingChunk newChunk;
		newChunk.m_allocation = CreateHostVisibleBuffer((size_t) chunkSize);
		SetObjectName(VK_OBJECT_TYPE_BUFFER, (uint64_t) newChunk.m_allocation.m_buffer, "Upload ring");
		frame.m_ringChunks.push_back(newChunk);
		chunk = &frame.m_ringChunks.back();
		alignedOffset = 0;
	}

	VulkanRingChunk& ringChunk = *chunk;
	ringChunk.m_used = alignedOffset + size;
	out_mapped = ringChunk.m_allocation.m_mapped + alignedOffset;

	VulkanBufferSlice slice;
	slice.m_buffer = ringChunk.m_allocation.m_buffer;
	slice.m_offset = alignedOffset;
	slice.m_size = size;
	return slice;
}



//----------------------------------------------------------------------------------------------------------------------
VulkanImage VulkanRenderer::CreateImage(IntVec2 const& dims, VkFormat format, VkImageUsageFlags usage, VkSampleCountFlagBits samples, uint32_t mipLevels, VkImageAspectFlags aspect)
{
	VulkanImage image;
	image.m_format = format;
	image.m_aspect = aspect;
	image.m_layout = VK_IMAGE_LAYOUT_UNDEFINED;
	image.m_samples = samples;
	image.m_mipLevels = mipLevels;

	VkImageCreateInfo imageInfo = {};
	imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
	imageInfo.imageType = VK_IMAGE_TYPE_2D;
	imageInfo.format = format;
	imageInfo.extent.width = (uint32_t) dims.x;
	imageInfo.extent.height = (uint32_t) dims.y;
	imageInfo.extent.depth = 1;
	imageInfo.mipLevels = mipLevels;
	imageInfo.arrayLayers = 1;
	imageInfo.samples = samples;
	imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
	imageInfo.usage = usage;
	imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	VK_CHECK(vkCreateImage(m_device, &imageInfo, nullptr, &image.m_image), "Failed to create image");

	VkMemoryRequirements requirements = {};
	vkGetImageMemoryRequirements(m_device, image.m_image, &requirements);

	VkMemoryAllocateInfo allocInfo = {};
	allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	allocInfo.allocationSize = requirements.size;
	allocInfo.memoryTypeIndex = FindMemoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	VK_CHECK(vkAllocateMemory(m_device, &allocInfo, nullptr, &image.m_memory), "Failed to allocate image memory");

	VK_CHECK(vkBindImageMemory(m_device, image.m_image, image.m_memory, 0), "Failed to bind image memory");

	VkImageViewCreateInfo viewInfo = {};
	viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
	viewInfo.image = image.m_image;
	viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
	viewInfo.format = format;
	viewInfo.subresourceRange.aspectMask = aspect;
	viewInfo.subresourceRange.baseMipLevel = 0;
	viewInfo.subresourceRange.levelCount = mipLevels;
	viewInfo.subresourceRange.baseArrayLayer = 0;
	viewInfo.subresourceRange.layerCount = 1;
	VK_CHECK(vkCreateImageView(m_device, &viewInfo, nullptr, &image.m_view), "Failed to create image view");

	return image;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::TransitionImageMips(VkCommandBuffer commandBuffer, VkImage image, VkImageAspectFlags aspect, VkImageLayout oldLayout, VkImageLayout newLayout, uint32_t baseMip, uint32_t numMips)
{
	VkImageMemoryBarrier2 barrier = {};
	barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
	barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
	barrier.srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT;
	barrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
	barrier.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
	barrier.oldLayout = oldLayout;
	barrier.newLayout = newLayout;
	barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.image = image;
	barrier.subresourceRange.aspectMask = aspect;
	barrier.subresourceRange.baseMipLevel = baseMip;
	barrier.subresourceRange.levelCount = numMips;
	barrier.subresourceRange.baseArrayLayer = 0;
	barrier.subresourceRange.layerCount = 1;

	VkDependencyInfo dependencyInfo = {};
	dependencyInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
	dependencyInfo.imageMemoryBarrierCount = 1;
	dependencyInfo.pImageMemoryBarriers = &barrier;
	vkCmdPipelineBarrier2(commandBuffer, &dependencyInfo);
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::TransitionImage(VkCommandBuffer commandBuffer, VulkanImage& image, VkImageLayout newLayout)
{
	if (image.m_image == VK_NULL_HANDLE)
	{
		return;
	}
	if (image.m_layout == newLayout)
	{
		return;
	}

	TransitionImageMips(commandBuffer, image.m_image, image.m_aspect, image.m_layout, newLayout, 0, image.m_mipLevels);
	image.m_layout = newLayout;
}



//----------------------------------------------------------------------------------------------------------------------
VkCommandBuffer VulkanRenderer::BeginImmediateCommands()
{
	// vkResetCommandBuffer isn't loaded, so the pool is reset instead, which resets the one buffer in it
	VK_CHECK(vkResetCommandPool(m_device, m_immediateCommandPool, 0), "Failed to reset immediate command pool");

	VkCommandBufferBeginInfo beginInfo = {};
	beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	VK_CHECK(vkBeginCommandBuffer(m_immediateCommandBuffer, &beginInfo), "Failed to begin immediate command buffer");

	return m_immediateCommandBuffer;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::EndImmediateCommands()
{
	// The caller holds m_queueMutex
	VK_CHECK(vkEndCommandBuffer(m_immediateCommandBuffer), "Failed to end immediate command buffer");

	VkCommandBufferSubmitInfo commandBufferInfo = {};
	commandBufferInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
	commandBufferInfo.commandBuffer = m_immediateCommandBuffer;

	VkSubmitInfo2 submitInfo = {};
	submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
	submitInfo.commandBufferInfoCount = 1;
	submitInfo.pCommandBufferInfos = &commandBufferInfo;
	VK_CHECK(vkQueueSubmit2(m_queue, 1, &submitInfo, m_immediateFence), "Failed to submit immediate commands");

	VK_CHECK(vkWaitForFences(m_device, 1, &m_immediateFence, VK_TRUE, UINT64_MAX), "Failed to wait for immediate commands");
	VK_CHECK(vkResetFences(m_device, 1, &m_immediateFence), "Failed to reset immediate fence");
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::UploadTexturePixels(VulkanImage& image, void const* pixels, size_t numBytes, IntVec2 const& dims)
{
	VulkanBufferAllocation staging = CreateHostVisibleBuffer(numBytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
	memcpy(staging.m_mapped, pixels, numBytes);

	std::unique_lock lock(m_queueMutex);
	VkCommandBuffer commandBuffer = BeginImmediateCommands();

	TransitionImageMips(commandBuffer, image.m_image, image.m_aspect, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, image.m_mipLevels);

	VkBufferImageCopy copyRegion = {};
	copyRegion.imageSubresource.aspectMask = image.m_aspect;
	copyRegion.imageSubresource.mipLevel = 0;
	copyRegion.imageSubresource.baseArrayLayer = 0;
	copyRegion.imageSubresource.layerCount = 1;
	copyRegion.imageExtent.width = (uint32_t) dims.x;
	copyRegion.imageExtent.height = (uint32_t) dims.y;
	copyRegion.imageExtent.depth = 1;
	vkCmdCopyBufferToImage(commandBuffer, staging.m_buffer, image.m_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copyRegion);

	for (uint32_t mip = 1; mip < image.m_mipLevels; ++mip)
	{
		uint32_t const srcMip = mip - 1;
		TransitionImageMips(commandBuffer, image.m_image, image.m_aspect, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, srcMip, 1);

		int const srcWidth = GetMipDimension(dims.x, srcMip);
		int const srcHeight = GetMipDimension(dims.y, srcMip);
		int const dstWidth = GetMipDimension(dims.x, mip);
		int const dstHeight = GetMipDimension(dims.y, mip);

		VkImageBlit blit = {};
		blit.srcSubresource.aspectMask = image.m_aspect;
		blit.srcSubresource.mipLevel = srcMip;
		blit.srcSubresource.baseArrayLayer = 0;
		blit.srcSubresource.layerCount = 1;
		blit.srcOffsets[0] = { 0, 0, 0 };
		blit.srcOffsets[1] = { srcWidth, srcHeight, 1 };
		blit.dstSubresource.aspectMask = image.m_aspect;
		blit.dstSubresource.mipLevel = mip;
		blit.dstSubresource.baseArrayLayer = 0;
		blit.dstSubresource.layerCount = 1;
		blit.dstOffsets[0] = { 0, 0, 0 };
		blit.dstOffsets[1] = { dstWidth, dstHeight, 1 };
		vkCmdBlitImage(commandBuffer, image.m_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, image.m_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_LINEAR);
	}

	if (image.m_mipLevels > 1)
	{
		TransitionImageMips(commandBuffer, image.m_image, image.m_aspect, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, 0, image.m_mipLevels - 1);
	}
	uint32_t const lastMip = image.m_mipLevels - 1;
	TransitionImageMips(commandBuffer, image.m_image, image.m_aspect, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, lastMip, 1);

	EndImmediateCommands();
	image.m_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

	// The fence was waited on, so the staging memory isn't in use anymore
	vkDestroyBuffer(m_device, staging.m_buffer, nullptr);
	vkFreeMemory(m_device, staging.m_memory, nullptr);
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::DeferReleaseBuffer(VulkanBufferAllocation const& allocation)
{
	std::unique_lock lock(m_deferredReleasesMutex);
	if (m_device == VK_NULL_HANDLE)
	{
		return;
	}
	if (allocation.m_buffer == VK_NULL_HANDLE && allocation.m_memory == VK_NULL_HANDLE)
	{
		return;
	}

	VulkanDeferredRelease release;
	release.m_frameSerial = m_frameSerial;
	release.m_buffer = allocation.m_buffer;
	release.m_memory = allocation.m_memory;
	m_deferredReleases.push_back(release);
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::DeferReleaseImage(VulkanImage const& image)
{
	std::unique_lock lock(m_deferredReleasesMutex);
	if (m_device == VK_NULL_HANDLE)
	{
		return;
	}
	if (image.m_image == VK_NULL_HANDLE && image.m_view == VK_NULL_HANDLE && image.m_memory == VK_NULL_HANDLE)
	{
		return;
	}

	VulkanDeferredRelease release;
	release.m_frameSerial = m_frameSerial;
	release.m_image = image.m_image;
	release.m_imageView = image.m_view;
	release.m_memory = image.m_memory;
	m_deferredReleases.push_back(release);
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::DeferReleaseShaderModule(VkShaderModule module)
{
	std::unique_lock lock(m_deferredReleasesMutex);
	if (m_device == VK_NULL_HANDLE)
	{
		return;
	}
	if (module == VK_NULL_HANDLE)
	{
		return;
	}

	VulkanDeferredRelease release;
	release.m_frameSerial = m_frameSerial;
	release.m_shaderModule = module;
	m_deferredReleases.push_back(release);
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::OnShaderReleased(uint32_t shaderUniqueID)
{
	// Pull the pipelines out under their own lock, then queue them for release under the deferred lock. The two locks
	// are never held together.
	std::vector<VkPipeline> pipelinesToRelease;
	{
		std::unique_lock pipelinesLock(m_pipelinesMutex);
		for (auto iter = m_pipelines.begin(); iter != m_pipelines.end(); )
		{
			uint64_t const key = iter->first;
			if ((uint32_t) (key >> 16) == shaderUniqueID)
			{
				pipelinesToRelease.push_back(iter->second);
				iter = m_pipelines.erase(iter);
			}
			else
			{
				++iter;
			}
		}
	}

	if (m_device == VK_NULL_HANDLE)
	{
		return;
	}

	std::unique_lock deferredLock(m_deferredReleasesMutex);
	for (VkPipeline pipeline : pipelinesToRelease)
	{
		VulkanDeferredRelease release;
		release.m_frameSerial = m_frameSerial;
		release.m_pipeline = pipeline;
		m_deferredReleases.push_back(release);
	}
}



//----------------------------------------------------------------------------------------------------------------
void VulkanRenderer::ReleaseDeferred(uint64_t completedFrameSerial)
{
	std::unique_lock lock(m_deferredReleasesMutex);
	while (!m_deferredReleases.empty() && m_deferredReleases.front().m_frameSerial <= completedFrameSerial)
	{
		DestroyDeferredRelease(m_deferredReleases.front());
		m_deferredReleases.pop_front();
	}
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::DestroyDeferredRelease(VulkanDeferredRelease const& release)
{
	if (release.m_pipeline != VK_NULL_HANDLE)
	{
		vkDestroyPipeline(m_device, release.m_pipeline, nullptr);
	}
	if (release.m_shaderModule != VK_NULL_HANDLE)
	{
		vkDestroyShaderModule(m_device, release.m_shaderModule, nullptr);
	}
	if (release.m_imageView != VK_NULL_HANDLE)
	{
		vkDestroyImageView(m_device, release.m_imageView, nullptr);
	}
	if (release.m_image != VK_NULL_HANDLE)
	{
		vkDestroyImage(m_device, release.m_image, nullptr);
	}
	if (release.m_buffer != VK_NULL_HANDLE)
	{
		vkDestroyBuffer(m_device, release.m_buffer, nullptr);
	}
	if (release.m_memory != VK_NULL_HANDLE)
	{
		vkFreeMemory(m_device, release.m_memory, nullptr);
	}
}



//----------------------------------------------------------------------------------------------------------------------
VkSampler VulkanRenderer::CreateOrGetSampler(SamplerFilter filter, SamplerAddressMode addressMode)
{
	uint32_t const key = ((uint32_t) filter << 8) | (uint32_t) addressMode;
	auto found = m_samplers.find(key);
	if (found != m_samplers.end())
	{
		return found->second;
	}

	VkFilter vkFilter = VK_FILTER_NEAREST;
	VkSamplerMipmapMode mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
	float maxAnisotropy = 0.f;
	GetVkSamplerFilterModes(filter, vkFilter, mipmapMode, maxAnisotropy);
	VkSamplerAddressMode vkAddressMode = GetVkSamplerAddressMode(addressMode);

	bool const useAnisotropy = m_supportsAnisotropy && maxAnisotropy > 1.f;
	float supportedMaxAnisotropy = 1.f;
	if (useAnisotropy)
	{
		float const deviceMaxAnisotropy = m_physicalDeviceProperties.limits.maxSamplerAnisotropy;
		supportedMaxAnisotropy = maxAnisotropy;
		if (supportedMaxAnisotropy > deviceMaxAnisotropy)
		{
			supportedMaxAnisotropy = deviceMaxAnisotropy;
		}
	}

	VkSamplerCreateInfo samplerInfo = {};
	samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
	samplerInfo.magFilter = vkFilter;
	samplerInfo.minFilter = vkFilter;
	samplerInfo.mipmapMode = mipmapMode;
	samplerInfo.addressModeU = vkAddressMode;
	samplerInfo.addressModeV = vkAddressMode;
	samplerInfo.addressModeW = vkAddressMode;
	samplerInfo.mipLodBias = 0.f;
	samplerInfo.anisotropyEnable = useAnisotropy ? VK_TRUE : VK_FALSE;
	samplerInfo.maxAnisotropy = supportedMaxAnisotropy;
	samplerInfo.compareEnable = VK_FALSE;
	samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;
	samplerInfo.minLod = 0.f;
	samplerInfo.maxLod = VK_LOD_CLAMP_NONE;
	samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
	samplerInfo.unnormalizedCoordinates = VK_FALSE;

	VkSampler sampler = VK_NULL_HANDLE;
	VK_CHECK(vkCreateSampler(m_device, &samplerInfo, nullptr, &sampler), "Failed to create sampler");
	m_samplers[key] = sampler;
	return sampler;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::DestroySamplerStates()
{
	if (m_device != VK_NULL_HANDLE)
	{
		for (auto& samplerPair : m_samplers)
		{
			VkSampler sampler = samplerPair.second;
			vkDestroySampler(m_device, sampler, nullptr);
		}
	}
	m_samplers.clear();
	m_currentSampler = VK_NULL_HANDLE;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::DestroyBlendStates()
{
	// Blend state lives in the pipelines, so there's nothing to destroy here
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::DestroyDepthStencilState()
{
	// Depth state lives in the pipelines, so there's nothing to destroy here
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanRenderer::DestroyRasterizerState()
{
	// Rasterizer state lives in the pipelines and dynamic state, so there's nothing to destroy here
}



//----------------------------------------------------------------------------------------------------------------------
TextureID VulkanRenderer::MakeTexture()
{
	auto texResult = new VulkanTexture();
	std::unique_lock lock(m_texturesMutex);
	TextureID texID = RequestTextureID();
	m_textures[texID] = texResult;
	return texID;
}



//----------------------------------------------------------------------------------------------------------------------
ShaderID VulkanRenderer::MakeShader(ShaderConfig const& config)
{
	auto shaderResult = new VulkanShader(config);
	std::unique_lock lock(m_shadersMutex);
	ShaderID shaderID = RequestShaderID();
	m_shaders[shaderID] = shaderResult;
	return shaderID;
}



//----------------------------------------------------------------------------------------------------------------------
ConstantBufferID VulkanRenderer::MakeConstantBuffer(size_t initialSize)
{
	auto cbResult = new VulkanConstantBuffer();
	cbResult->Initialize(initialSize);
	std::unique_lock lock(m_constantBuffersMutex);
	ConstantBufferID cbID = RequestConstantBufferID();
	m_constantBuffers[cbID] = cbResult;
	return cbID;
}



//----------------------------------------------------------------------------------------------------------------------
VertexBufferID VulkanRenderer::MakeVertexBuffer()
{
	auto vbResult = new VulkanVertexBuffer();
	std::unique_lock lock(m_vertexBuffersMutex);
	VertexBufferID vbID = RequestVertexBufferID();
	m_vertexBuffers[vbID] = vbResult;
	return vbID;
}



//----------------------------------------------------------------------------------------------------------------------
InstanceBufferID VulkanRenderer::MakeInstanceBuffer()
{
	auto ibResult = new VulkanInstanceBuffer();
	std::unique_lock lock(m_instanceBuffersMutex);
	InstanceBufferID ibID = RequestInstanceBufferID();
	m_instanceBuffers[ibID] = ibResult;
	return ibID;
}



//----------------------------------------------------------------------------------------------------------------------
SwapchainID VulkanRenderer::MakeSwapchain()
{
	auto scResult = new VulkanSwapchain();
	std::unique_lock lock(m_swapchainsMutex);
	SwapchainID scID = RequestSwapchainID();
	m_swapchains[scID] = scResult;
	return scID;
}



//----------------------------------------------------------------------------------------------------------------------
GPUBuffer* VulkanRenderer::MakeGPUBuffer(GpuBufferConfig const& config)
{
	return new VulkanGPUBuffer(config);
}

#endif // RENDERER_VULKAN
