// Bradley Christensen - 2022-2026
#include "Game/Framework/EngineBuildPreferences.h"

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#include "WebApplication.h"



//----------------------------------------------------------------------------------------------------------------------
void MainGameLoop();



//----------------------------------------------------------------------------------------------------------------------
// main
//
// Creates the Application and hands the browser a per-frame callback. With simulate_infinite_loop = true,
// emscripten_set_main_loop never returns, so shutdown happens inside MainGameLoop once the app is quitting.
//
int main()
{
	g_app = new WebApplication();
	g_app->Startup();
	emscripten_set_main_loop(MainGameLoop, 0, true);
	return 0;
}



//----------------------------------------------------------------------------------------------------------------------
// Called once per browser frame
//
void MainGameLoop()
{
	if (g_app == nullptr)
	{
		return;
	}

	if (g_app->IsQuitting())
	{
		g_app->Shutdown(); // WebApplication::Shutdown cancels the main loop
		delete g_app;
		g_app = nullptr;
		return;
	}

	g_app->RunFrame();
}

#endif // __EMSCRIPTEN__