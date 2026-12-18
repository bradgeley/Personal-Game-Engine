// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "VulkanInstanceBuffer.h"
#include "VulkanGPUBuffer.h"



//----------------------------------------------------------------------------------------------------------------------
void VulkanInstanceBuffer::InitializeInternal(size_t instanceSize, size_t initialInstanceCount /*= 0*/)
{
	ReleaseResources();

	m_instanceSize = instanceSize;

	GpuBufferConfig config;
	config.m_bufferType = BufferType::InstanceBuffer;
	m_gpuBuffer = new VulkanGPUBuffer(config);

	if (instanceSize > 0 && initialInstanceCount > 0)
	{
		m_gpuBuffer->Initialize(m_instanceSize * initialInstanceCount);
	}
}

#endif // RENDERER_VULKAN
