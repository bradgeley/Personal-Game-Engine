// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(RENDERER_WEBGL)

#include <GLES3/gl3.h>
#include <emscripten/threading.h>



//----------------------------------------------------------------------------------------------------------------------
// WebGL only works on the browser's main thread (the thread that made the context). Assets load on job threads, so GPU
// objects keep their data on the CPU and only make GL calls when this is true, catching up on the next bind.
//
inline bool IsOnWebGLThread()
{
	return emscripten_is_main_browser_thread() != 0;
}

#endif // RENDERER_WEBGL
