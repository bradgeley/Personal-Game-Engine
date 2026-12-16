// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_WEBGL)

#include "Engine/Renderer/Swapchain.h"



//----------------------------------------------------------------------------------------------------------------------
// WebGLSwapchain
//
// The canvas's default framebuffer. The browser presents it when the frame callback returns, so there is nothing to do.
//
class WebGLSwapchain : public Swapchain
{
	friend class WebGLRenderer;

protected:

	WebGLSwapchain() = default;
	WebGLSwapchain(WebGLSwapchain const& copy) = delete;
	virtual ~WebGLSwapchain() = default;

public:

	virtual void ReleaseResources() override;
	virtual void Present() override;
};

#endif // RENDERER_WEBGL
