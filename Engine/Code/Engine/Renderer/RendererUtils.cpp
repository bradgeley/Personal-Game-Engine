// Bradley Christensen - 2022-2026
#include "RendererUtils.h"
#include "Renderer.h"
#include "Engine/Core/EngineCommon.h"
#include "Engine/Core/StringUtils.h"

#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_D3D11)
#include "D3D11/D3D11Renderer.h"
#endif
#if defined(RENDERER_VULKAN)
#include "Vulkan/VulkanRenderer.h"
#endif
#if defined(RENDERER_WEBGL)
#include "WebGL/WebGLRenderer.h"
#endif



//----------------------------------------------------------------------------------------------------------------------
uint32_t RendererUtils::InvalidID = UINT32_MAX;



//----------------------------------------------------------------------------------------------------------------------
static RendererBackend GetDefaultBackend()
{
	#if defined(RENDERER_D3D11)
		return RendererBackend::D3D11;
	#elif defined(RENDERER_WEBGL)
		return RendererBackend::WebGL;
	#elif defined(RENDERER_VULKAN)
		return RendererBackend::Vulkan;
	#else
		return RendererBackend::Default;
	#endif
}



//----------------------------------------------------------------------------------------------------------------------
static Renderer* MakeRendererForBackend(RendererBackend backend, RendererConfig const& config)
{
	UNUSED(config);

	#if defined(RENDERER_D3D11)
		if (backend == RendererBackend::D3D11)
		{
			return new D3D11Renderer(config);
		}
	#endif

	#if defined(RENDERER_VULKAN)
		if (backend == RendererBackend::Vulkan && VulkanRenderer::IsSupported())
		{
			return new VulkanRenderer(config);
		}
	#endif

	#if defined(RENDERER_WEBGL)
		if (backend == RendererBackend::WebGL)
		{
			return new WebGLRenderer(config);
		}
	#endif

	return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
Renderer* RendererUtils::MakeRenderer(RendererConfig const& config)
{
	RendererBackend requested = config.m_backend;
	if (requested == RendererBackend::Default)
	{
		requested = GetDefaultBackend();
	}

	Renderer* renderer = MakeRendererForBackend(requested, config);
	if (!renderer)
	{
		// Not compiled in, or the machine can't run it (no Vulkan driver, too old a GPU)
		renderer = MakeRendererForBackend(GetDefaultBackend(), config);
	}
	return renderer;
}



//----------------------------------------------------------------------------------------------------------------------
bool RendererUtils::IsBackendCompiledIn(RendererBackend backend)
{
	switch (backend)
	{
		case RendererBackend::Default:
			return true;
		case RendererBackend::D3D11:
			#if defined(RENDERER_D3D11)
				return true;
			#else
				return false;
			#endif
		case RendererBackend::Vulkan:
			#if defined(RENDERER_VULKAN)
				return true;
			#else
				return false;
			#endif
		case RendererBackend::WebGL:
			#if defined(RENDERER_WEBGL)
				return true;
			#else
				return false;
			#endif
		default:
			return false;
	}
}



//----------------------------------------------------------------------------------------------------------------------
char const* RendererUtils::GetBackendUnavailableReason(RendererBackend backend)
{
	if (!IsBackendCompiledIn(backend))
	{
		return "it isn't built into this exe";
	}

	#if defined(RENDERER_VULKAN)
		if (backend == RendererBackend::Vulkan)
		{
			return VulkanRenderer::GetUnsupportedReason();
		}
	#endif
	return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
char const* RendererUtils::GetBackendName(RendererBackend backend)
{
	switch (backend)
	{
		case RendererBackend::Default:	return "Default";
		case RendererBackend::D3D11:	return "D3D11";
		case RendererBackend::Vulkan:	return "Vulkan";
		case RendererBackend::WebGL:	return "WebGL";
		default:						return "Unknown";
	}
}



//----------------------------------------------------------------------------------------------------------------------
RendererBackend RendererUtils::GetBackendFromName(char const* name, RendererBackend fallback)
{
	if (!name)
	{
		return fallback;
	}

	std::string const lowerName = StringUtils::GetToLower(name);
	if (lowerName == "default")
	{
		return RendererBackend::Default;
	}
	if (lowerName == "d3d11")
	{
		return RendererBackend::D3D11;
	}
	if (lowerName == "vulkan")
	{
		return RendererBackend::Vulkan;
	}
	if (lowerName == "webgl")
	{
		return RendererBackend::WebGL;
	}
	return fallback;
}
