// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_WEBGL)

#include "Engine/Renderer/Texture.h"
#include <cstdint>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// WebGLTexture
//
// Pixels made off the GL thread wait on the CPU until the texture is next bound (see IsOnWebGLThread).
// Swapchain backbuffer and depth "textures" are the canvas's default framebuffer, so they have no GL texture.
//
class WebGLTexture : public Texture
{
	friend class WebGLRenderer;

public:

	WebGLTexture() = default;

	virtual void ReleaseResources() override;
	virtual bool IsValid() const override;
	virtual bool CreateFromImage(Image const& image, bool createMipMap = true, bool isRenderTarget = false) override;
	virtual void CopyTo(Swapchain* swapchain) override;

	void InitAsDefaultFramebuffer(IntVec2 const& dimensions);
	uint32_t GetOrUploadHandle(); // 0 if it has no pixels yet

private:

	void Upload();

private:

	uint32_t m_handle = 0;
	bool m_isDefaultFramebuffer = false;
	bool m_hasPendingUpload = false;
	bool m_pendingCreateMipMap = false;
	std::vector<uint8_t> m_pendingPixels;
};

#endif // RENDERER_WEBGL
