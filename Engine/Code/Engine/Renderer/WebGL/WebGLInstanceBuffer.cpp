// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_WEBGL)

#include "WebGLInstanceBuffer.h"
#include "WebGLGPUBuffer.h"



//----------------------------------------------------------------------------------------------------------------------
void WebGLInstanceBuffer::InitializeInternal(size_t instanceSize, size_t initialInstanceCount /*= 0*/)
{
	ReleaseResources();

	m_instanceSize = instanceSize;

	GpuBufferConfig config;
	config.m_bufferType = BufferType::InstanceBuffer;
	m_gpuBuffer = new WebGLGPUBuffer(config);
	if (instanceSize > 0 && initialInstanceCount > 0)
	{
		m_gpuBuffer->Reserve(m_instanceSize * initialInstanceCount);
	}
}

#endif // RENDERER_WEBGL
