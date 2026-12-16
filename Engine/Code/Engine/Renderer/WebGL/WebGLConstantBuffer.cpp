// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_WEBGL)

#include "WebGLConstantBuffer.h"
#include "WebGLGPUBuffer.h"
#include "Engine/Core/ErrorUtils.h"



//----------------------------------------------------------------------------------------------------------------------
void WebGLConstantBuffer::Initialize(size_t byteWidth)
{
	ReleaseResources();

	ASSERT_OR_DIE(byteWidth > 0, "WebGLConstantBuffer::Initialize - Invalid byte width");
	ASSERT_OR_DIE(byteWidth % 16 == 0, "WebGLConstantBuffer::Initialize - requested size is not 16 byte aligned.");

	GpuBufferConfig config;
	config.m_bufferType = BufferType::ConstantBuffer;
	m_gpuBuffer = new WebGLGPUBuffer(config);
	m_gpuBuffer->Initialize(byteWidth);
}

#endif // RENDERER_WEBGL
