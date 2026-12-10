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
#define PERF_WINDOW_LOG_ENGINE_FRAME_DATA
#define PERF_WINDOW_TIME_GPU_DRAWS // Per-draw GPU timing in the perf window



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
#endif



//----------------------------------------------------------------------------------------------------------------------
// Audio System
//
#define AUDIO_SYSTEM_ENABLED
#define AUDIO_SYSTEM_USE_MINI_AUDIO



//----------------------------------------------------------------------------------------------------------------------
// Warning suppression
//
#pragma warning(disable: 4530) // Disables warning from exceptions being disabled