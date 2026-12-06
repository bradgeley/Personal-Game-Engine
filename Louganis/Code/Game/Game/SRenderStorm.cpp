// Bradley Christensen - 2022-2026
#include "SRenderStorm.h"
#include "SCRenderer.h"
#include "Engine/ECS/SystemContext.h"
#include "SCStorm.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexUtils.h"
#include "Engine/Renderer/Vertex_PCU.h"



//----------------------------------------------------------------------------------------------------------------------
void SRenderStorm::Startup()
{
	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();

	AddReadDependencies<SCStorm>();
	AddWriteDependencies<SCRenderer>();

	constexpr int numSides = 1024;
	constexpr int numVerts = numSides * 3;
	SCStorm& scStorm = g_ecs->GetSingleton<SCStorm>();
	scStorm.m_stormCircleVertexBuffer = renderer.MakeVertexBuffer<Vertex_PCU>(numVerts);
	
	VertexUtils::AddVertsForDisc2D(
		*renderer.GetVertexBuffer(scStorm.m_stormCircleVertexBuffer),
		Vec2::ZeroVector,
		1.f,
		1024,
		Rgba8::White,
		AABB2::ZeroToOne
	);
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderStorm::Run(SystemContext const& context) const
{
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();

	SCStorm const& scStorm = context.GetSingletonConst<SCStorm>();
	VertexBuffer* stormCircleVBO = renderer.GetVertexBuffer(scStorm.m_stormCircleVertexBuffer);

	ModelConstants stormConstants;
	stormConstants.m_modelMatrix = Mat44::CreateTranslation3D(scStorm.m_stormLocation.x, scStorm.m_stormLocation.y, 0.f);
	stormConstants.m_modelMatrix.AppendUniformScale2D(scStorm.m_stormRadius);
	Rgba8 stormTint = Rgba8::DarkViolet;
	stormTint.GetAsFloats(stormConstants.m_modelRgba);
	stormConstants.m_modelRgba[3] = 0.25f;

	renderer.SetBlendMode(BlendMode::Alpha);
	renderer.SetModelConstants(stormConstants);
	renderer.BindTexture(); // No texture
	renderer.BindShader();  // No shader (for now)
	renderer.DrawVertexBuffer(*stormCircleVBO);

	renderer.ResetModelConstants();
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderStorm::Shutdown() const
{
	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();

	SCStorm& scStorm = g_ecs->GetSingleton<SCStorm>();
	renderer.ReleaseVertexBuffer(scStorm.m_stormCircleVertexBuffer);
}
