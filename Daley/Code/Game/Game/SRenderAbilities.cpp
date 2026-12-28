// Bradley Christensen - 2022-2026
#include "SRenderAbilities.h"
#include "Ability.h"
#include "CTransform.h"
#include "CAbility.h"
#include "CPlaceable.h"
#include "SCCamera.h"
#include "SCRenderer.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/Vertex_PCU.h"



//----------------------------------------------------------------------------------------------------------------------
void SRenderAbilities::Startup()
{
	AddWriteAllDependencies();

	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();
	scRenderer.m_laserVBO = renderer.MakeVertexBuffer<Vertex_PCU>();
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderAbilities::Shutdown() const
{
	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();
	if (scRenderer.m_laserVBO != RendererUtils::InvalidID)
	{
		renderer.ReleaseVertexBuffer(scRenderer.m_laserVBO);
		scRenderer.m_laserVBO = RendererUtils::InvalidID;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderAbilities::Run(SystemContext const& context) const
{
	// Read Dependencies
	auto& transStorage = context.GetArrayStorageConst<CTransform>();
	SCCamera const& camera = context.GetSingletonConst<SCCamera>();

	// Write Dependencies
	auto& abilityStorage = context.GetMapStorage<CAbility>();
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
	Renderer const& renderer = *scRenderer.GetRenderer();
	// Spawning, anything else that abilities use

	// Fetched once here instead of by every ability
	AbilityRenderContext renderContext;
	renderContext.m_discIBO = renderer.GetInstanceBuffer(scRenderer.m_discInstanceBuffer);
	renderContext.m_laserVBO = renderer.GetVertexBuffer(scRenderer.m_laserVBO);
	renderContext.m_cameraBounds = camera.m_worldCamera.GetTranslatedOrthoBounds2D();
	renderContext.m_laserVBO->ClearVerts();

	for (auto it = context.Iterate<CAbility, CTransform>(); it.IsValid(); ++it)
	{
		CAbility const& ability = abilityStorage[it];
		CTransform const& transform = transStorage[it];

		CPlaceable const* placeable = context.GetComponentConst<CPlaceable>(it.GetEntityID()); // Enemies don't have one
		if (placeable && placeable->m_isGhost)
		{
			continue;
		}

		for (Ability* abilityInstance : ability.m_abilities)
		{
			abilityInstance->Render(context, ability, transform.m_pos, renderContext);
		}
	}
}
