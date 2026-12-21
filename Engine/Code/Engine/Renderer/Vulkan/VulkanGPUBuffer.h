// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "Engine/Renderer/GPUBuffer.h"
#include "VulkanInternal.h"



//----------------------------------------------------------------------------------------------------------------------
// A buffer and its memory, mapped for the CPU to write into
struct VulkanBufferAllocation
{
	VkBuffer		m_buffer	= VK_NULL_HANDLE;
	VkDeviceMemory	m_memory	= VK_NULL_HANDLE;
	uint8_t*		m_mapped	= nullptr;
	VkDeviceSize	m_size		= 0;
};



//----------------------------------------------------------------------------------------------------------------------
// Where a buffer's data is on the GPU for this frame
struct VulkanBufferSlice
{
	VkBuffer		m_buffer	= VK_NULL_HANDLE;
	VkDeviceSize	m_offset	= 0;
	VkDeviceSize	m_size		= 0;
};



//----------------------------------------------------------------------------------------------------------------------
// Vulkan GPU Buffer
//
// D3D11 hands out fresh memory every time a dynamic buffer is mapped with WRITE_DISCARD. Vulkan doesn't, so each write
// is copied into the current frame's upload ring instead, which is reused once the GPU finishes that frame. A buffer
// whose data hasn't changed for long enough that its ring memory gets recycled moves into a buffer of its own.
//
class VulkanGPUBuffer : public GPUBuffer
{
	friend class VulkanRenderer;

public:

	explicit VulkanGPUBuffer(GpuBufferConfig const& config);
	virtual ~VulkanGPUBuffer() override;

	virtual void Initialize(size_t byteWidth) override;
	virtual void ReleaseResources() override;
	virtual void UpdateGPUBuffer() override; // Does nothing: the upload waits for a draw, which is on the main thread

	// Uploads if dirty, and returns where the data is for draws this frame. Empty slice if there's no data.
	VulkanBufferSlice GetSliceForDraw();

private:

	void UploadToRing();
	void CopyToRing();
	void ReleaseDedicatedBuffer();

private:

	VulkanBufferSlice		m_slice;
	uint64_t				m_sliceFrameSerial	= 0;	// Frame whose upload ring holds m_slice, when not dedicated
	uint64_t				m_dataFrameSerial	= 0;	// Frame the data last changed in. Older than m_sliceFrameSerial once it's been copied forward
	VulkanBufferAllocation	m_dedicated;				// Set once the data stopped changing
};

#endif // RENDERER_VULKAN
