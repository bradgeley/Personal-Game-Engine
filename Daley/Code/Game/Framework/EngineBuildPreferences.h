// Bradley Christensen - 2022-2026
#pragma once



//----------------------------------------------------------------------------------------------------------------------
// Engine Build Preferences
//



//----------------------------------------------------------------------------------------------------------------------
// Performance
//
//#define DISABLE_ASSERTS
//#define PERF_WINDOW_DISPLAY_ENGINE_SECTION
#if !defined(__EMSCRIPTEN__)
	#define PERF_WINDOW_TIME_GPU_DRAWS // Per-draw GPU timing in the perf window (WebGL2 has no reliable timer queries)
#endif



//----------------------------------------------------------------------------------------------------------------------
// ECS. Without these, the masks have 64 bits
//
#define ECS_USE_32_BIT_COMPONENT_MASK // At most 32 components, tags included
#define ECS_USE_32_BIT_SINGLETON_MASK



//----------------------------------------------------------------------------------------------------------------------
// Debugging
//
#if defined(_DEBUG)
	#define DEBUG_MEMORY_LEAKS
	#define NAME_USE_DEBUG_STRING
#endif
#define DEBUG_NAMES
#define DEBUG_ASSET_MANAGER



//----------------------------------------------------------------------------------------------------------------------
// Renderer
//
#if defined(_WIN32)
	#define RENDERER_D3D11
	#if __has_include(<vulkan/vulkan.h>) // Needs the Vulkan SDK; picked at startup in the video settings
		#define RENDERER_VULKAN
	#endif
#elif defined(__EMSCRIPTEN__)
	#define RENDERER_WEBGL
#endif



//----------------------------------------------------------------------------------------------------------------------
// Audio System
//
#define AUDIO_SYSTEM_ENABLED
#define AUDIO_SYSTEM_USE_MINI_AUDIO



//----------------------------------------------------------------------------------------------------------------------
// Warning suppression
//
#if defined(_MSC_VER)
	#pragma warning(disable: 4530) // Disables warning from exceptions being disabled
#endif