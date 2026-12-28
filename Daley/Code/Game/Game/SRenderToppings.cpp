// Bradley Christensen - 2022-2026
#include "SRenderToppings.h"
#include "CProjectile.h"
#include "CRender.h"
#include "CTower.h"
#include "GameCommon.h"
#include "RenderDepth.h"
#include "SCAssetManager.h"
#include "SCRenderer.h"
#include "SpriteShaderCPU.h"
#include "ToppingDef.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/GridSpriteSheet.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Math/Noise.h"
#include "Engine/Renderer/InstanceBuffer.h"
#include "Engine/Renderer/Renderer.h"



//----------------------------------------------------------------------------------------------------------------------
void SRenderToppings::Startup()
{
	AddReadDependencies<CRender, CTower, CProjectile, SCAssetManager>();
	AddWriteDependencies<SCRenderer>();

	SCAssetManager& scAssetManager = g_ecs->GetSingleton<SCAssetManager>();
	AssetManager& assetManager = *scAssetManager.GetAssetManager();

	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();

	// Toppings can share a sheet. Each still holds its own ref to it, but there's one instance buffer per sheet.
	for (ToppingDef const& toppingDef : ToppingDef::GetAllToppingDefs())
	{
		AssetID const sheetID = assetManager.AsyncLoad<GridSpriteSheet>(toppingDef.m_spriteSheetName);
		scRenderer.m_toppingSpriteSheets.push_back(sheetID);
		if (scRenderer.m_instancesPerSpriteSheet.find(sheetID) == scRenderer.m_instancesPerSpriteSheet.end())
		{
			scRenderer.m_instancesPerSpriteSheet[sheetID] = renderer.MakeInstanceBuffer<SpriteInstance>();
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderToppings::Shutdown() const
{
	SCAssetManager& scAssetManager = g_ecs->GetSingleton<SCAssetManager>();
	AssetManager& assetManager = *scAssetManager.GetAssetManager();

	// The instance buffers are released by SRenderEntities
	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	for (AssetID sheetID : scRenderer.m_toppingSpriteSheets)
	{
		assetManager.Release(sheetID);
	}
	scRenderer.m_toppingSpriteSheets.clear();
}



//----------------------------------------------------------------------------------------------------------------------
// Sprite sheets are drawn in no particular order, so the depth is what layers the toppings. They all fit within half a
// tile row in front of whatever they're on, so they're still behind anything in the next row.
//
static float GetToppingDepth(CRender const& render, int toppingIndex)
{
	float const rowDepth = RenderDepth::GetDepthForRow(render.m_renderLayer, 1) - RenderDepth::GetDepthForRow(render.m_renderLayer, 0);
	float const fractionOfRow = 0.5f * static_cast<float>(toppingIndex + 1) / static_cast<float>(StaticGameSettings::s_absoluteToppingLimit);
	return render.GetRenderDepth() - rowDepth * fractionOfRow;
}



//----------------------------------------------------------------------------------------------------------------------
// Towers never turn, so each gets its own random rotation, or they'd all look the same. It comes from where the tower is, so
// it doesn't change from frame to frame or after loading. Projectiles have to line up with their sprite, so they don't get one.
//
static float GetToppingOrientation(CRender const& render, ToppingDef const& toppingDef, bool isProjectile)
{
	if (isProjectile)
	{
		return render.GetRenderOrientation();
	}
	int const halfTileX = MathUtils::RoundF(render.m_pos.x * 2.f); // Towers can be centered on half tiles
	int const halfTileY = MathUtils::RoundF(render.m_pos.y * 2.f);
	return 360.f * Noise::GetNoiseZeroToOne2D(halfTileX, halfTileY, toppingDef.m_zOrder);
}



//----------------------------------------------------------------------------------------------------------------------
static void AddToppingInstances(CRender const& render, ToppingList const& toppings, bool isProjectile, AssetManager const& assetManager,
	SCRenderer& scRenderer)
{
	Renderer const& renderer = *scRenderer.GetRenderer();

	for (int i = 0; i < toppings.GetCount(); ++i)
	{
		ToppingDef const& toppingDef = *toppings.Get(i);
		AssetID const sheetID = scRenderer.m_toppingSpriteSheets[toppingDef.m_zOrder];
		GridSpriteSheet const* spriteSheet = assetManager.Get<GridSpriteSheet>(sheetID);
		if (!spriteSheet)
		{
			continue; // Not loaded yet
		}

		Name const animName = isProjectile ? toppingDef.m_projectileAnimName : toppingDef.m_towerAnimName;
		SpriteAnimationDef const* animDef = spriteSheet->GetAnimationDef(animName);
		if (!animDef)
		{
			continue; // Doesn't show on this
		}

		SpriteInstance instance;
		instance.m_position = Vec3(render.GetRenderPosition(), GetToppingDepth(render, i));
		instance.m_orientation = GetToppingOrientation(render, toppingDef, isProjectile);
		instance.m_rgba = Rgba8(255, 255, 255, render.m_tint.a);
		instance.m_outlineRgba = Rgba8::TransparentBlack;
		instance.m_dims = spriteSheet->GetSpriteDimensions() * render.m_renderRadius * 2.f;
		instance.m_indoorLight = 255;
		instance.m_outdoorLight = 255;
		instance.m_spriteIndex = animDef->MakeAnimInstance().GetCurrentSpriteIndex();

		InstanceBuffer* ibo = renderer.GetInstanceBuffer(scRenderer.m_instancesPerSpriteSheet[sheetID]);
		ASSERT_OR_DIE(ibo != nullptr, "SRenderToppings::Run - Invalid instance buffer.");
		ibo->AddInstance(instance);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderToppings::Run(SystemContext const& context) const
{
	// Read Dependencies
	auto const& renderStorage = context.GetArrayStorageConst<CRender>();
	SCAssetManager const& scAssetManager = context.GetSingletonConst<SCAssetManager>();
	AssetManager const& assetManager = *scAssetManager.GetAssetManager();

	// Write Dependencies
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();

	for (auto it = context.Iterate<CTower, CRender>(); it.IsValid(); ++it)
	{
		CTower const* tower = context.GetComponentConst<CTower>(it);
		CRender const& render = renderStorage[it];
		if (!tower->m_toppings.IsEmpty() && render.GetIsInCameraView())
		{
			AddToppingInstances(render, tower->m_toppings, false, assetManager, scRenderer);
		}
	}

	for (auto it = context.Iterate<CProjectile, CRender>(); it.IsValid(); ++it)
	{
		CProjectile const* projectile = context.GetComponentConst<CProjectile>(it);
		CRender const& render = renderStorage[it];
		if (!projectile->m_toppings.IsEmpty() && render.GetIsInCameraView())
		{
			AddToppingInstances(render, projectile->m_toppings, true, assetManager, scRenderer);
		}
	}
}
