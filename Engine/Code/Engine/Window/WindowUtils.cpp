// Bradley Christensen - 2022-2026
#include "WindowUtils.h"

#if defined(_WIN32)
#include "Win32/Win32Window.h"
#elif defined(__EMSCRIPTEN__)
#include "Emscripten/EmscriptenWindow.h"
#endif



//----------------------------------------------------------------------------------------------------------------------
Window* WindowUtils::MakeWindow(WindowConfig const& config)
{
#if defined(_WIN32)
    return new Win32Window(config);
#elif defined(__EMSCRIPTEN__)
    return new EmscriptenWindow(config);
#else
	return nullptr;
#endif // _WIN32
}
