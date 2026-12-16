// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_WEBGL)

#include "WebGLGPUBuffer.h"
#include "WebGLInternal.h"
#include "Engine/Core/ErrorUtils.h"



//----------------------------------------------------------------------------------------------------------------------
WebGLGPUBuffer::WebGLGPUBuffer(GpuBufferConfig const& config) : GPUBuffer(config)
{
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLGPUBuffer::Initialize(size_t byteWidth)
{
	// Constant buffers are made with their size up front, so give them that many (zeroed) bytes to upload
	if (m_config.m_bufferType == BufferType::ConstantBuffer && m_cpuBuffer.size() < byteWidth)
	{
		m_cpuBuffer.resize(byteWidth, 0);
	}
	m_isDirty = true;
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLGPUBuffer::ReleaseResources()
{
	if (m_handle != 0 && IsOnWebGLThread())
	{
		GLuint handle = (GLuint) m_handle;
		glDeleteBuffers(1, &handle);
	}
	m_handle = 0;
	m_gpuBufferSize = 0;
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLGPUBuffer::UpdateGPUBuffer()
{
	if (!m_isDirty || m_cpuBuffer.empty() || !IsOnWebGLThread())
	{
		return;
	}

	GLenum target = (GLenum) GetTarget();
	if (m_handle == 0)
	{
		GLuint handle = 0;
		glGenBuffers(1, &handle);
		m_handle = handle;
		m_gpuBufferSize = 0;
	}

	glBindBuffer(target, (GLuint) m_handle);
	if (m_cpuBuffer.size() > m_gpuBufferSize)
	{
		// Orphan and regrow
		glBufferData(target, (GLsizeiptr) m_cpuBuffer.size(), m_cpuBuffer.data(), GL_DYNAMIC_DRAW);
		m_gpuBufferSize = m_cpuBuffer.size();
	}
	else
	{
		glBufferSubData(target, 0, (GLsizeiptr) m_cpuBuffer.size(), m_cpuBuffer.data());
	}

	m_isDirty = false;
}



//----------------------------------------------------------------------------------------------------------------------
uint32_t WebGLGPUBuffer::GetHandle() const
{
	return m_handle;
}



//----------------------------------------------------------------------------------------------------------------------
uint32_t WebGLGPUBuffer::GetTarget() const
{
	switch (m_config.m_bufferType)
	{
		case BufferType::IndexBuffer:		return GL_ELEMENT_ARRAY_BUFFER;
		case BufferType::ConstantBuffer:	return GL_UNIFORM_BUFFER;
		default:							return GL_ARRAY_BUFFER;
	}
}

#endif // RENDERER_WEBGL
