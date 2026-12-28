// Bradley Christensen - 2022-2026
#include "SRenderUI.h"
#include "Ability.h"
#include "AbilityDef.h"
#include "EntityDef.h"
#include "FlavorDef.h"
#include "CPlaceable.h"
#include "CRender.h"
#include "CTower.h"
#include "CTransform.h"
#include "SCRenderer.h"
#include "SCInputSystem.h"
#include "SCRunData.h"
#include "SCWorld.h"
#include "STowerSpawner.h"
#include "ToppingDef.h"
#include "TowerVeterancy.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/VertexUtils.h"
#include "Engine/Renderer/Vertex_PCU.h"



// The corner brackets around whatever is pinned for the inspection card
static constexpr float SELECTION_BRACKET_PADDING = 1.2f;				// How far out from the entity's edge the corners sit
static constexpr float SELECTION_BRACKET_ARM_FRACTION = 0.3f;		// Of the bracketed square's width
static constexpr float SELECTION_BRACKET_THICKNESS_FRACTION = 0.06f;
static constexpr float SELECTION_BRACKET_MIN_THICKNESS = 0.05f;		// So small enemies' brackets don't get too thin
static Rgba8 const SELECTION_BRACKET_TINT = Rgba8(255, 230, 0, 255);



//----------------------------------------------------------------------------------------------------------------------
void SRenderUI::Startup()
{
	m_runOnMainThread = true; // Draws
	AddWriteAllDependencies();

	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();

	scRenderer.m_immediateVBO = renderer.MakeVertexBuffer<Vertex_PCU>();
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderUI::Shutdown() const
{
	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();

	if (scRenderer.m_immediateVBO != RendererUtils::InvalidID)
	{
		renderer.ReleaseVertexBuffer(scRenderer.m_immediateVBO);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Does nothing if the entity isn't a tower
//
static void AddTowerRangeVerts(SystemContext const& context, VertexBuffer& untexturedVerts, EntityID tower)
{
	if (tower == EntityID::Invalid || !context.IsValid(tower))
	{
		return;
	}

	CPlaceable const* placeable = context.GetComponentConst<CPlaceable>(tower);
	CAbility const* abilityComp = context.GetComponentConst<CAbility>(tower);
	CTransform const* transform = context.GetComponentConst<CTransform>(tower);
	if (!placeable || !abilityComp || !transform)
	{
		return;
	}

	for (Ability* const& ability : abilityComp->m_abilities)
	{
		ability->AddDebugVerts(untexturedVerts, context, *abilityComp);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// The box with these two points as opposite corners, whichever way round they are
//
static AABB2 GetBoundsBetween(Vec2 const& a, Vec2 const& b)
{
	return AABB2(MathUtils::Min(a.x, b.x), MathUtils::Min(a.y, b.y), MathUtils::Max(a.x, b.x), MathUtils::Max(a.y, b.y));
}



//----------------------------------------------------------------------------------------------------------------------
// Four L-shaped corners around a square, each arm a fraction of the square's size
//
static void AddSelectionBracketVerts(VertexBuffer& untexturedVerts, Vec2 const& center, float halfSize)
{
	float const thickness = MathUtils::Max(halfSize * 2.f * SELECTION_BRACKET_THICKNESS_FRACTION, SELECTION_BRACKET_MIN_THICKNESS);
	float const armLength = halfSize * 2.f * SELECTION_BRACKET_ARM_FRACTION;
	for (float const xSign : { -1.f, 1.f })
	{
		for (float const ySign : { -1.f, 1.f })
		{
			Vec2 const corner = center + Vec2(xSign * halfSize, ySign * halfSize);
			Vec2 const horizontalEnd = corner + Vec2(-xSign * armLength, -ySign * thickness);
			Vec2 const verticalEnd = corner + Vec2(-xSign * thickness, -ySign * armLength);
			VertexUtils::AddVertsForAABB2(untexturedVerts, GetBoundsBetween(corner, horizontalEnd), SELECTION_BRACKET_TINT);
			VertexUtils::AddVertsForAABB2(untexturedVerts, GetBoundsBetween(corner, verticalEnd), SELECTION_BRACKET_TINT);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Corner brackets around the pinned tower or enemy, so it's clear which one the card is showing
//
static void AddPinnedSelectionVerts(SystemContext const& context, VertexBuffer& untexturedVerts, EntityID pinned)
{
	if (pinned == EntityID::Invalid || !context.IsValid(pinned))
	{
		return;
	}

	CPlaceable const* placeable = context.GetComponentConst<CPlaceable>(pinned);
	CTransform const* transform = context.GetComponentConst<CTransform>(pinned);
	if (placeable && transform)
	{
		float const halfSize = static_cast<float>(MathUtils::Max(placeable->m_dims.x, placeable->m_dims.y)) * 0.5f * SELECTION_BRACKET_PADDING;
		AddSelectionBracketVerts(untexturedVerts, transform->m_pos, halfSize);
		return;
	}

	CRender const* render = context.GetComponentConst<CRender>(pinned);
	if (render)
	{
		float const halfSize = render->m_renderRadius * SELECTION_BRACKET_PADDING;
		AddSelectionBracketVerts(untexturedVerts, render->GetRenderPosition(), halfSize);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderUI::Run(SystemContext const& context) const
{
	// Read Dependencies
	SCInputSystem const& scInput = context.GetSingletonConst<SCInputSystem>();
	RunData const& runData = *context.GetSingletonConst<SCRunData>().m_data;
	
	// Write Dependencies
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();
	VertexBuffer& untexturedVerts = *renderer.GetVertexBuffer(scRenderer.m_immediateVBO);
	untexturedVerts.ClearVerts();

	if (scInput.m_towerPlacementIndex != -1)
	{
		if (scInput.m_towerUnderCursor != EntityID::Invalid)
		{
			RenderSwirlPreview(context, scInput.m_towerSwirlRequest);
		}
		else
		{
			RenderTowerPlacementPreview(context, scInput.m_towerPlacementRequest);
		}
	}
	else if (ToppingDef const* toppingDef = runData.GetUnlockedTopping(scInput.m_toppingIndex))
	{
		RenderToppingPreview(context, *toppingDef);
	}
	else
	{
		// The ranges of the tower under the mouse and the pinned tower, if they're different
		AddTowerRangeVerts(context, untexturedVerts, scInput.m_towerUnderCursor);
		if (scInput.m_pinnedEntity != scInput.m_towerUnderCursor)
		{
			AddTowerRangeVerts(context, untexturedVerts, scInput.m_pinnedEntity);
		}
	}
	AddPinnedSelectionVerts(context, untexturedVerts, scInput.m_pinnedEntity);

	renderer.BindTexture();
	renderer.BindShader();
	renderer.DrawVertexBuffer(scRenderer.m_immediateVBO);
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderUI::RenderTowerPlacementPreview(SystemContext const& context, TowerPlacementRequest const& placementInfo) const
{
	// Read Dependencies
	SCInputSystem const& scInput = context.GetSingletonConst<SCInputSystem>();
	SCWorld const& scWorld = context.GetSingletonConst<SCWorld>();
	RunData const& runData = *context.GetSingletonConst<SCRunData>().m_data;

	// Write Dependencies
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
	Renderer const& renderer = *scRenderer.GetRenderer();
	VertexBuffer& untexturedVerts = *renderer.GetVertexBuffer(scRenderer.m_immediateVBO);

	EntityDef const* def = EntityDef::GetEntityDef(placementInfo.m_towerEntityName);
	CPlaceable const& placeable = def->m_placeable.value();
	CTower towerCopy = def->m_tower.has_value() ? *def->m_tower : CTower();

	CPlaceable placeableCopy = placeable;
	placeableCopy.m_botLeftTile = scInput.m_towerPlacementRequest.m_botLeftTileCoords;

	CAbility tempAbilityComp;
	if (def->m_ability.has_value())
	{
		for (Ability* ability : def->m_ability->m_abilities)
		{
			tempAbilityComp.m_abilities.push_back(ability->DeepCopy());
		}
	}

	if (placementInfo.m_flavorName != Name::Invalid)
	{
		FlavorDef const* flavorDef = FlavorDef::GetFlavorDef(placementInfo.m_flavorName);
		ASSERT_OR_DIE(flavorDef, StringUtils::StringF("SRenderUI::RenderTowerPlacementPreview: FlavorDef not found for flavor: %s", placementInfo.m_flavorName.ToCStr()).c_str());
		towerCopy.m_flavors.Add(*flavorDef);
		for (Name ability : flavorDef->m_abilities)
		{
			if (ability == Name::Invalid)
			{
				continue;
			}
			AbilityDef const* abilityDef = AbilityDef::GetAbilityDef(ability);
			tempAbilityComp.m_abilities.push_back(abilityDef->MakeAbilityInstance());
		}

		tempAbilityComp.m_attributes += flavorDef->m_attributes;
	}

	for (auto& mod : runData.m_activeRunModifiers)
	{
		mod->ApplyToAbility(tempAbilityComp, towerCopy);
	}

	for (auto& ability : tempAbilityComp.m_abilities)
	{
		ability->AddDebugVertsAtLocation(untexturedVerts, context, tempAbilityComp, placementInfo.m_worldPos);
	}

	scWorld.ForEachPlayableTileInRegion(placementInfo.m_botLeftTileCoords, placementInfo.m_topRightTileCoords, [&](IntVec2 const& tileCoords)
	{
		bool isTileValid = scWorld.DoesTileMatchTagQuery(tileCoords, placeable.m_tileTagQuery);
		Rgba8 tileTint = isTileValid ? Rgba8(0, 255, 0, 127) : Rgba8(255, 0, 0, 127);
		tileTint = placementInfo.m_canAfford ? tileTint : Rgba8(255, 255, 0, 127); // Yellow if can't afford
		VertexUtils::AddVertsForAABB2(untexturedVerts, scWorld.GetTileBounds(tileCoords), tileTint);
		return true;
	});
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderUI::RenderSwirlPreview(SystemContext const& context, TowerSwirlRequest const& placementInfo) const
{
	// Read Dependencies
	SCInputSystem const& scInput = context.GetSingletonConst<SCInputSystem>();
	SCWorld const& scWorld = context.GetSingletonConst<SCWorld>();
	RunData const& runData = *context.GetSingletonConst<SCRunData>().m_data;

	// Write Dependencies
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
	Renderer const& renderer = *scRenderer.GetRenderer();
	VertexBuffer& untexturedVerts = *renderer.GetVertexBuffer(scRenderer.m_immediateVBO);

	CPlaceable const* placeable = context.GetComponentConst<CPlaceable>(scInput.m_towerUnderCursor);
	if (!placeable)
	{
		return;
	}

	// Red if this swirl can never work on this tower, yellow if it can later. Same checks as STowerSpawner::CanSwirl.
	// Walls have no abilities, so a flavor can't go into them (yet). Towers earn each swirl by reaching max level, see TowerVeterancy.h
	CAbility const* ability = context.GetComponentConst<CAbility>(scInput.m_towerUnderCursor);
	CTower const* tower = context.GetComponentConst<CTower>(scInput.m_towerUnderCursor);
	bool const isFlavorIntoWall = (!ability || !tower) && placementInfo.m_flavor != Name::Invalid;
	bool const hasFlavorAlready = tower && tower->m_flavors.Has(placementInfo.m_flavor) && !placeable->m_isFlavorHidden; // Don't give away a Random Flavor ghost's roll
	bool const isAtSwirlLimit = tower && tower->m_flavors.GetCount() >= runData.GetIntAttribute("SwirlLimit", 0);
	bool const hasTopping = tower && !tower->m_toppings.IsEmpty();
	bool const isBelowMaxLevel = tower && !TowerVeterancy::IsMaxLevel(tower->m_veterancyLevel);

	Rgba8 tileTint = Rgba8(0, 255, 0, 127);
	if (isFlavorIntoWall || hasFlavorAlready || isAtSwirlLimit || hasTopping)
	{
		tileTint = Rgba8(255, 0, 0, 127);
	}
	else if (!placementInfo.m_canAfford || isBelowMaxLevel)
	{
		tileTint = Rgba8(255, 255, 0, 127);
	}

	scWorld.ForEachPlayableTileInRegion(placeable->m_botLeftTile, placeable->m_botLeftTile + placeable->m_dims + IntVec2(-1, -1), [&](IntVec2 const& tileCoords)
	{
		VertexUtils::AddVertsForAABB2(untexturedVerts, scWorld.GetTileBounds(tileCoords), tileTint);
		return true;
	});
}



//----------------------------------------------------------------------------------------------------------------------
// Marks every tower on screen while a topping is picked: green if it can take it now, yellow if it can later (not max level, or
// not enough gold). Ones that never can are only marked, in red, while the mouse is on them.
//
void SRenderUI::RenderToppingPreview(SystemContext const& context, ToppingDef const& toppingDef) const
{
	// Read Dependencies
	SCInputSystem const& scInput = context.GetSingletonConst<SCInputSystem>();
	SCWorld const& scWorld = context.GetSingletonConst<SCWorld>();

	// Write Dependencies
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
	Renderer const& renderer = *scRenderer.GetRenderer();
	VertexBuffer& untexturedVerts = *renderer.GetVertexBuffer(scRenderer.m_immediateVBO);

	for (auto it = context.Iterate<CPlaceable, CRender>(); it.IsValid(); ++it)
	{
		EntityID const tower = it.GetEntityID();
		CRender const* render = context.GetComponentConst<CRender>(tower);
		if (!render->GetIsInCameraView())
		{
			continue;
		}

		TowerToppingResult const result = STowerSpawner::CanAddTopping(tower, toppingDef.m_name, context);
		Rgba8 tileTint = Rgba8(255, 0, 0, 127);
		if (result == TowerToppingResult::Success)
		{
			tileTint = Rgba8(0, 255, 0, 127);
		}
		else if (result == TowerToppingResult::NotMaxLevel || result == TowerToppingResult::CannotAfford)
		{
			tileTint = Rgba8(255, 255, 0, 127);
		}
		else if (tower != scInput.m_towerUnderCursor)
		{
			continue;
		}

		CPlaceable const* placeable = context.GetComponentConst<CPlaceable>(tower);
		scWorld.ForEachPlayableTileInRegion(placeable->m_botLeftTile, placeable->m_botLeftTile + placeable->m_dims + IntVec2(-1, -1), [&](IntVec2 const& tileCoords)
		{
			VertexUtils::AddVertsForAABB2(untexturedVerts, scWorld.GetTileBounds(tileCoords), tileTint);
			return true;
		});
	}
}
