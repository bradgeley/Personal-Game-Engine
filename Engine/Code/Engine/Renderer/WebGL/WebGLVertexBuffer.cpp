// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_WEBGL)

#include "WebGLVertexBuffer.h"
#include "WebGLGPUBuffer.h"



//----------------------------------------------------------------------------------------------------------------------
void WebGLVertexBuffer::InitializeInternal(size_t vertSize, size_t initialVertCount /*= 0*/)
{
	ReleaseResources();

	m_vertSize = vertSize;

	GpuBufferConfig config;
	config.m_bufferType = BufferType::VertexBuffer;
	m_gpuBuffer = new WebGLGPUBuffer(config);
	if (vertSize > 0 && initialVertCount > 0)
	{
		m_gpuBuffer->Reserve(m_vertSize * initialVertCount);
	}
}

#endif // RENDERER_WEBGL
