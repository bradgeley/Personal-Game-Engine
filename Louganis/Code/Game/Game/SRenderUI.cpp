// Bradley Christensen - 2022-2025
#include "SRenderUI.h"
#include "Engine/ECS/SystemContext.h"
#include "CHealth.h"
#include "CRender.h"
#include "SCRenderer.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/Vertex_PCU.h"
#include "Engine/Renderer/VertexUtils.h"
#include "Engine/Renderer/VertexBuffer.h"



//----------------------------------------------------------------------------------------------------------------------
void SRenderUI::Startup()
{
	AddReadDependencies<CHealth, CRender>();
	AddWriteDependencies<SCRenderer>();

	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();
	scRenderer.m_uiVBO = renderer.MakeVertexBuffer<Vertex_PCU>();
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderUI::Run(SystemContext const& context) const
{
	auto& renderStorage = context.GetArrayStorageConst<CRender>();
	auto& healthStorage = context.GetArrayStorageConst<CHealth>();
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();

	VertexBuffer& vbo = *renderer.GetVertexBuffer(scRenderer.m_uiVBO);
	vbo.ClearVerts();

	// Render Health bars
	for (auto it = context.Iterate<CRender, CHealth>(); it.IsValid(); ++it)
	{
		CRender const& render = renderStorage[it];
		if (!render.GetIsInCameraView())
		{
			continue;
		}

		CHealth const& health = healthStorage[it];

		if (health.GetNeverShowHealthBar())
		{
			continue;
		}

		if (health.m_currentHealth == health.m_maxHealth || health.m_maxHealth <= 0.f)
		{
			continue;
		}

		float healthPercentage = health.m_currentHealth / health.m_maxHealth;

		Vec2 headLocation = render.GetRenderPosition() + Vec2(0.f, 0.55f * render.m_renderRadius);
		float healthBarWidth = render.m_renderRadius * 0.75f;
		AABB2 backgroundVerts;
		backgroundVerts.SetCenter(headLocation);
		backgroundVerts.SetDimsAboutCenter(Vec2(healthBarWidth, 0.0833f));
		AABB2 healthVerts = backgroundVerts;
		healthVerts.maxs.x = healthVerts.mins.x + healthBarWidth * healthPercentage;
		VertexUtils::AddVertsForAABB2(vbo, backgroundVerts, Rgba8::DarkGray);
		VertexUtils::AddVertsForAABB2(vbo, healthVerts, Rgba8::Crimson);
	}

	renderer.SetModelMatrix(Mat44::Identity);
	renderer.BindTexture();
	renderer.BindShader();
	renderer.DrawVertexBuffer(vbo);
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderUI::Shutdown() const
{
	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();
	renderer.ReleaseVertexBuffer(scRenderer.m_uiVBO);
}
