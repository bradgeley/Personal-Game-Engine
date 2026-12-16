// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_WEBGL)

#include "WebGLTexture.h"
#include "WebGLInternal.h"
#include "Engine/Assets/Image.h"
#include "Engine/Core/EngineCommon.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Renderer/Rgba8.h"
#include <cstring>



//----------------------------------------------------------------------------------------------------------------------
void WebGLTexture::ReleaseResources()
{
	if (m_handle != 0 && IsOnWebGLThread())
	{
		GLuint handle = (GLuint) m_handle;
		glDeleteTextures(1, &handle);
	}
	m_handle = 0;
	m_hasPendingUpload = false;
	m_pendingPixels.clear();
	m_pendingPixels.shrink_to_fit();
}



//----------------------------------------------------------------------------------------------------------------------
bool WebGLTexture::IsValid() const
{
	return m_isDefaultFramebuffer || m_handle != 0 || m_hasPendingUpload;
}



//----------------------------------------------------------------------------------------------------------------------
bool WebGLTexture::CreateFromImage(Image const& image, bool createMipMap /*= true*/, bool isRenderTarget /*= false*/)
{
	UNUSED(isRenderTarget);

	m_dimensions = image.GetPixels().GetDimensions();
	ASSERT_OR_DIE(m_dimensions.x > 0 && m_dimensions.y > 0, "WebGLTexture::CreateFromImage - empty image.");

	size_t numBytes = (size_t) m_dimensions.x * (size_t) m_dimensions.y * sizeof(Rgba8);
	m_pendingPixels.resize(numBytes);
	memcpy(m_pendingPixels.data(), image.GetPixels().GetRawData(), numBytes);
	m_pendingCreateMipMap = createMipMap;
	m_hasPendingUpload = true;

	if (IsOnWebGLThread())
	{
		Upload();
	}
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLTexture::CopyTo(Swapchain* swapchain)
{
	// Rendering goes straight to the canvas framebuffer, there is no separate backbuffer to resolve
	UNUSED(swapchain);
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLTexture::InitAsDefaultFramebuffer(IntVec2 const& dimensions)
{
	ReleaseResources();
	m_isDefaultFramebuffer = true;
	m_dimensions = dimensions;
}



//----------------------------------------------------------------------------------------------------------------------
uint32_t WebGLTexture::GetOrUploadHandle()
{
	if (m_hasPendingUpload && IsOnWebGLThread())
	{
		Upload();
	}
	return m_handle;
}



//----------------------------------------------------------------------------------------------------------------------
void WebGLTexture::Upload()
{
	if (m_handle == 0)
	{
		GLuint handle = 0;
		glGenTextures(1, &handle);
		m_handle = handle;
	}

	// A unit shaders never read, so the renderer's cached unit bindings stay right
	glActiveTexture(GL_TEXTURE0 + 15);
	glBindTexture(GL_TEXTURE_2D, (GLuint) m_handle);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

	// Row 0 of the image is uploaded first, so v = 0 samples it, same as D3D11
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_dimensions.x, m_dimensions.y, 0, GL_RGBA, GL_UNSIGNED_BYTE, m_pendingPixels.data());

	if (m_pendingCreateMipMap)
	{
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 1000);
		glGenerateMipmap(GL_TEXTURE_2D);
	}
	else
	{
		// Without this, a mipmapping sampler would make the texture incomplete (sampling black). D3D11 just uses level 0.
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
	}

	m_hasPendingUpload = false;
	m_pendingPixels.clear();
	m_pendingPixels.shrink_to_fit();
}

#endif // RENDERER_WEBGL
