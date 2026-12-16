// Bradley Christensen - 2022-2026
#include "SInitView.h"
#include "CRender.h"
#include "SCCamera.h"
#include "SCRenderer.h"
#include "SCWindow.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/GeometryUtils.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Window/Window.h"
#include <thread>



//----------------------------------------------------------------------------------------------------------------------
void SInitView::Startup()
{
	m_runOnMainThread = true; // Draws
    AddReadDependencies<SCCamera>();
    AddWriteDependencies<CRender, SCRenderer, SCWindow>();

	m_systemSplittingNumJobs = std::thread::hardware_concurrency() - 1;
}



//----------------------------------------------------------------------------------------------------------------------
void SInitView::PreRun(SystemContext const& context) const
{
	// Read Dependencies
	SCCamera const& camera = context.GetSingletonConst<SCCamera>();

	// Write Dependencies
	Renderer& renderer = *context.GetSingleton<SCRenderer>().GetRenderer();
	Window* window = context.GetSingleton<SCWindow>().GetWindow();

	//renderer.BeginWindowLetterboxed(window, StaticWorldSettings::s_visibleWorldAspect);
	renderer.BeginWindow(window);
	renderer.BeginCamera(&camera.m_worldCamera);
	renderer.ClearScreen(Rgba8::LightGray);
}



//----------------------------------------------------------------------------------------------------------------------
void SInitView::Run(SystemContext const& context) const
{
	// Read Dependencies
	SCCamera const& camera = context.GetSingletonConst<SCCamera>();

	// Write Dependencies
	auto& renderStorage = context.GetArrayStorage<CRender>();

    AABB2 cameraBounds = camera.m_worldCamera.GetTranslatedOrthoBounds2D();

    for (auto it = context.Iterate<CRender>(); it.IsValid(); ++it)
    {
        CRender& render = renderStorage[it];

        bool isInView = GeometryUtils::DoesDiscOverlapAABB(render.GetRenderPosition(), render.m_renderRadius, cameraBounds);
        render.SetIsInCameraView(isInView);
    }
}
