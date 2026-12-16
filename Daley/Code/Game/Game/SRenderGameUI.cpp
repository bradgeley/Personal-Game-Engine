// Bradley Christensen - 2022-2026
#include "SRenderGameUI.h"
#include "SCRenderer.h"
#include "SCUserInterface.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Renderer/Renderer.h"



//----------------------------------------------------------------------------------------------------------------------
void SRenderGameUI::Startup()
{
	m_runOnMainThread = true; // Draws
	AddReadDependencies<SCUserInterface>();
	AddWriteDependencies<SCRenderer>();
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderGameUI::Shutdown() const
{
	Renderer& renderer = *g_ecs->GetSingleton<SCRenderer>().GetRenderer();
	g_ecs->GetSingleton<SCUserInterface>().m_ui.ReleaseResources(renderer);
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderGameUI::Run(SystemContext const& context) const
{
	// Read Dependencies
	SCUserInterface const& userInterface = context.GetSingletonConst<SCUserInterface>();

	// Write Dependencies
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();

	userInterface.m_ui.Render(*scRenderer.GetRenderer());
}
