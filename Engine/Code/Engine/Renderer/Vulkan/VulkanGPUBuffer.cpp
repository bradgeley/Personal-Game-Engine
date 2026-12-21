// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "VulkanGPUBuffer.h"
#include "VulkanRenderer.h"
#include "Engine/Core/ErrorUtils.h"
#include <cstring>



//----------------------------------------------------------------------------------------------------------------------
VulkanGPUBuffer::VulkanGPUBuffer(GpuBufferConfig const& config) : GPUBuffer(config)
{
}



//----------------------------------------------------------------------------------------------------------------------
VulkanGPUBuffer::~VulkanGPUBuffer()
{
	ReleaseDedicatedBuffer();
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanGPUBuffer::Initialize(size_t byteWidth)
{
	ReleaseResources();
	m_gpuBufferSize = byteWidth;
	m_isDirty = true;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanGPUBuffer::ReleaseResources()
{
	ReleaseDedicatedBuffer();
	m_slice = VulkanBufferSlice();
	m_sliceFrameSerial = 0;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanGPUBuffer::UpdateGPUBuffer()
{
	// Constant buffers can be updated from job threads, and the upload ring belongs to the frame being recorded on the
	// main thread, so the upload happens in GetSliceForDraw. m_cpuBuffer stays the source of truth until then.
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanGPUBuffer::UploadToRing()
{
	m_isDirty = false;

	// The old data may still be read by a frame in flight, so it's never written over: it moves to a fresh slice
	ReleaseDedicatedBuffer();
	m_slice = VulkanBufferSlice();

	if (m_cpuBuffer.empty())
	{
		return;
	}

	CopyToRing();
	m_dataFrameSerial = m_sliceFrameSerial;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanGPUBuffer::CopyToRing()
{
	VulkanRenderer* renderer = VulkanRenderer::Get();
	ASSERT_OR_DIE(renderer, "VulkanGPUBuffer used without a Vulkan renderer");

	uint8_t* mapped = nullptr;
	m_slice = renderer->AllocateUploadMemory(m_cpuBuffer.size(), mapped);
	memcpy(mapped, m_cpuBuffer.data(), m_cpuBuffer.size());
	m_sliceFrameSerial = renderer->GetFrameSerial();
	m_gpuBufferSize = m_cpuBuffer.size();
}



//----------------------------------------------------------------------------------------------------------------------
VulkanBufferSlice VulkanGPUBuffer::GetSliceForDraw()
{
	if (m_isDirty)
	{
		UploadToRing();
	}

	if (m_slice.m_buffer == VK_NULL_HANDLE || m_dedicated.m_buffer != VK_NULL_HANDLE)
	{
		return m_slice;
	}

	VulkanRenderer* renderer = VulkanRenderer::Get();
	if (renderer->IsUploadMemoryFromThisFrame(m_sliceFrameSerial))
	{
		return m_slice;
	}

	if (m_dataFrameSerial == m_sliceFrameSerial)
	{
		// Unchanged since an earlier frame, whose ring this frame can't read: copy it forward once
		CopyToRing();
		return m_slice;
	}

	// Still unchanged after being copied forward, so it's probably static: give it a buffer of its own
	m_dedicated = renderer->CreateHostVisibleBuffer(m_cpuBuffer.size());
	memcpy(m_dedicated.m_mapped, m_cpuBuffer.data(), m_cpuBuffer.size());
	m_slice.m_buffer = m_dedicated.m_buffer;
	m_slice.m_offset = 0;
	m_slice.m_size = m_cpuBuffer.size();
	return m_slice;
}



//----------------------------------------------------------------------------------------------------------------------
void VulkanGPUBuffer::ReleaseDedicatedBuffer()
{
	if (m_dedicated.m_buffer == VK_NULL_HANDLE)
	{
		return;
	}

	VulkanRenderer* renderer = VulkanRenderer::Get();
	if (renderer)
	{
		renderer->DeferReleaseBuffer(m_dedicated);
	}
	m_dedicated = VulkanBufferAllocation();
}

#endif // RENDERER_VULKAN
