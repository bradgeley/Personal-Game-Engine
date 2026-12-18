// Bradley Christensen - 2022-2026
#pragma once
#include <cstdint>



class Renderer;
struct RendererConfig;



//----------------------------------------------------------------------------------------------------------------------
typedef uint32_t RenderTargetID;
typedef uint32_t ConstantBufferID;
typedef uint32_t VertexBufferID;
typedef uint32_t InstanceBufferID;
typedef uint32_t ShaderID;
typedef uint32_t TextureID;
typedef uint32_t SwapchainID;
typedef uint32_t FontID;



//----------------------------------------------------------------------------------------------------------------------
// Which graphics API the renderer runs on. Several can be compiled in (D3D11 and Vulkan on Windows); one is picked at startup.
enum class RendererBackend : uint8_t
{
	Default,	// The platform's usual one: D3D11 on Windows, WebGL in the browser
	D3D11,
	Vulkan,
	WebGL,
};



//----------------------------------------------------------------------------------------------------------------------
namespace RendererUtils
{
	// Makes config.m_backend if it was compiled in and the machine supports it, otherwise the platform default
	Renderer* MakeRenderer(RendererConfig const& config);

	bool IsBackendCompiledIn(RendererBackend backend);
	char const* GetBackendUnavailableReason(RendererBackend backend); // nullptr if MakeRenderer can use it
	char const* GetBackendName(RendererBackend backend);
	RendererBackend GetBackendFromName(char const* name, RendererBackend fallback); // Case insensitive

	extern uint32_t InvalidID;
}
