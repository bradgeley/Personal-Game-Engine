// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_VULKAN)

#include "VulkanConstantBuffer.h"
#include "VulkanGPUBuffer.h"
#include "Engine/Core/ErrorUtils.h"



//----------------------------------------------------------------------------------------------------------------------
void VulkanConstantBuffer::Initialize(size_t byteWidth)
{
	ReleaseResources();

	ASSERT_OR_DIE(byteWidth > 0, "VulkanConstantBuffer::Initialize - Invalid byte width");
	ASSERT_OR_DIE(byteWidth % 16 == 0, "VulkanConstantBuffer::Initialize - requested size is not 16 byte aligned.");

	GpuBufferConfig config;
	config.m_bufferType = BufferType::ConstantBuffer;
	m_gpuBuffer = new VulkanGPUBuffer(config);
	m_gpuBuffer->Initialize(byteWidth);
}

#endif // RENDERER_VULKAN
