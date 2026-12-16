// Bradley Christensen - 2022-2026
#include "SRenderLasers.h"
#include "SCRenderer.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"



//----------------------------------------------------------------------------------------------------------------------
void SRenderLasers::Startup()
{
	m_runOnMainThread = true; // Draws
    AddWriteDependencies<SCRenderer>();
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderLasers::Run(SystemContext const& context) const
{
	// Write Dependencies
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();

	// Every laser in one draw
	VertexBuffer& laserVBO = *renderer.GetVertexBuffer(scRenderer.m_laserVBO);
	if (!laserVBO.IsEmpty())
	{
		renderer.BindShader();
		renderer.BindTexture();
		renderer.DrawVertexBuffer(laserVBO);
	}
}
