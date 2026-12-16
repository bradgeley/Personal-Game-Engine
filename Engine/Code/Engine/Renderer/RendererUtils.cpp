// Bradley Christensen - 2022-2026
#include "RendererUtils.h"
#include "Engine/Core/EngineCommon.h"

#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_D3D11)
#include "D3D11/D3D11Renderer.h"
#elif defined(RENDERER_WEBGL)
#include "WebGL/WebGLRenderer.h"
#endif



//----------------------------------------------------------------------------------------------------------------------
uint32_t RendererUtils::InvalidID = UINT32_MAX;



//----------------------------------------------------------------------------------------------------------------------
Renderer* RendererUtils::MakeRenderer(RendererConfig const& config)
{
	#if defined(RENDERER_D3D11)
		return new D3D11Renderer(config);
	#elif defined(RENDERER_WEBGL)
		return new WebGLRenderer(config);
	#else
		UNUSED(config);
		return nullptr;
	#endif // RENDERER_D3D11
}