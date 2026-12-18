// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "VulkanVertexBuffer.h"
#include "VulkanGPUBuffer.h"



//----------------------------------------------------------------------------------------------------------------------
void VulkanVertexBuffer::InitializeInternal(size_t vertSize, size_t initialVertCount /*= 0*/)
{
	ReleaseResources();

	m_vertSize = vertSize;

	GpuBufferConfig config;
	config.m_bufferType = BufferType::VertexBuffer;
	m_gpuBuffer = new VulkanGPUBuffer(config);

	if (vertSize > 0 && initialVertCount > 0)
	{
		m_gpuBuffer->Initialize(m_vertSize * initialVertCount);
	}
}

#endif // RENDERER_VULKAN
