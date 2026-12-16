// Bradley Christensen - 2022-2026
#include "SRenderHealthBars.h"
#include "CHealth.h"
#include "CMovement.h"
#include "CRender.h"
#include "CTime.h"
#include "HealthBarShaderCPU.h"
#include "SCAssetManager.h"
#include "SCFlowField.h"
#include "SCRenderer.h"
#include "SCWorld.h"
#include "SpriteShaderCPU.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/GridSpriteSheet.h"
#include "Engine/Assets/ShaderAsset.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Renderer/ConstantBuffer.h"
#include "Engine/Renderer/InstanceBuffer.h"
#include "Engine/Renderer/Renderer.h"



//----------------------------------------------------------------------------------------------------------------------
void SRenderHealthBars::Startup()
{
	m_runOnMainThread = true; // Draws
	AddReadDependencies<CHealth, CRender, CMovement, CTime>();
	AddReadDependencies<SCAssetManager, SCFlowField, SCWorld>();
	AddWriteDependencies<SCRenderer>();

	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();
	SCAssetManager& scAssetManager = g_ecs->GetSingleton<SCAssetManager>();
	AssetManager& assetManager = *scAssetManager.GetAssetManager();

	scRenderer.m_healthBarConstantsBuffer = renderer.MakeConstantBuffer(sizeof(HealthBarRenderConstants));
	scRenderer.m_healthBarInstanceBuffer = renderer.MakeInstanceBuffer();

	InstanceBuffer& healthBarIBO = *renderer.GetInstanceBuffer(scRenderer.m_healthBarInstanceBuffer);
	healthBarIBO.Initialize<HealthBarInstance>();

	HealthBarRenderConstants constants;
	Rgba8::DarkGray.GetAsFloats(constants.m_backgroundTint);
	Rgba8::Crimson.GetAsFloats(constants.m_healthTint);
	Rgba8::Green.GetAsFloats(constants.m_poisonTint);
	Rgba8::Orange.GetAsFloats(constants.m_fireTint);
	constants.m_minIconSize = StaticGameSettings::s_minHealthBarIconSize;
	constants.m_maxIconSize = StaticGameSettings::s_maxHealthBarIconSize;
	constants.m_padding[0] = 0.f;
	constants.m_padding[1] = 0.f;

	ConstantBuffer& healthBarCBO = *renderer.GetConstantBuffer(scRenderer.m_healthBarConstantsBuffer);
	healthBarCBO.Update(constants);

	scRenderer.m_healthBarIconsSpriteSheet = assetManager.AsyncLoad<GridSpriteSheet>("Data/SpriteSheets/HealthBarIcons.xml");
	scRenderer.m_healthBarShaderAsset = assetManager.AsyncLoad<ShaderAsset>("Data/Shaders/HealthBarShader.xml");
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderHealthBars::Shutdown() const
{
	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();
	SCAssetManager& scAssetManager = g_ecs->GetSingleton<SCAssetManager>();
	AssetManager& assetManager = *scAssetManager.GetAssetManager();

	renderer.ReleaseConstantBuffer(scRenderer.m_healthBarConstantsBuffer);
	renderer.ReleaseInstanceBuffer(scRenderer.m_healthBarInstanceBuffer);

	assetManager.Release(scRenderer.m_healthBarIconsSpriteSheet);
	assetManager.Release(scRenderer.m_healthBarShaderAsset);
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderHealthBars::Run(SystemContext const& context) const
{
	// Read Dependencies
	auto& healthStorage = context.GetArrayStorageConst<CHealth>();
	auto& renderStorage = context.GetArrayStorageConst<CRender>();
	auto& movementStorage = context.GetArrayStorageConst<CMovement>();
	auto& timeStorage = context.GetArrayStorageConst<CTime>();
	SCAssetManager const& scAssetManager = context.GetSingletonConst<SCAssetManager>();
	AssetManager const& assetManager = *scAssetManager.GetAssetManager();
	SCFlowField const& scFlowField = context.GetSingletonConst<SCFlowField>();
	SCWorld const& world = context.GetSingletonConst<SCWorld>();

	// Write Dependencies
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();

	ShaderAsset const* healthBarShaderAsset = assetManager.Get<ShaderAsset>(scRenderer.m_healthBarShaderAsset);
	GridSpriteSheet const* healthBarIconsSpriteSheet = assetManager.Get<GridSpriteSheet>(scRenderer.m_healthBarIconsSpriteSheet);
	ConstantBuffer* spriteSheetCbo = renderer.GetConstantBuffer(scRenderer.m_spriteSheetConstantsBuffer);

	if (!healthBarShaderAsset || !healthBarIconsSpriteSheet || !spriteSheetCbo)
	{
		return;
	}

	InstanceBuffer& healthBarIBO = *renderer.GetInstanceBuffer(scRenderer.m_healthBarInstanceBuffer);
	healthBarIBO.ClearInstances();

	int maxNumIconsNeededToDraw = 0;

	for (auto it = context.Iterate<CRender, CHealth, CMovement, CTime>(); it.IsValid(); ++it)
	{
		CRender const& render = renderStorage[it];
		if (!render.GetIsInCameraView())
		{
			continue;
		}

		CHealth const& health = healthStorage[it];
		if (health.GetHealthReachedZero())
		{
			continue;
		}

		HealthBarInstance instance;
		instance.m_iconMask = health.m_affixIconMask;

		CTime const& time = timeStorage[it];

		if (health.GetIsProtected())
		{
			instance.m_iconMask |= static_cast<uint32_t>(HealthBarIconBit::Protected);
		}
		if (time.IsHasted())
		{
			instance.m_iconMask |= static_cast<uint32_t>(HealthBarIconBit::Hasted);
		}
		if (time.IsSlowed())
		{
			instance.m_iconMask |= static_cast<uint32_t>(HealthBarIconBit::Slowed);
		}
		if (health.GetIsSuppressingBurn())
		{
			instance.m_iconMask |= static_cast<uint32_t>(HealthBarIconBit::SuppressingBurn);
		}
		if (health.GetIsSuppressingPoison())
		{
			instance.m_iconMask |= static_cast<uint32_t>(HealthBarIconBit::SuppressingPoison);
		}

		// Count set bits, not matches: an affix and a live state could set the same icon
		int numIcons = 0;
		for (uint32_t mask = instance.m_iconMask; mask != 0; mask &= mask - 1)
		{
			++numIcons;
		}

		bool shouldShowHealthBar = (numIcons != 0 || health.m_currentHealth < health.m_maxHealth || health.m_currentBurn > 0.f || health.m_currentPoison > 0.f);
		if (!shouldShowHealthBar)
		{
			continue;
		}

		if (numIcons > maxNumIconsNeededToDraw)
		{
			maxNumIconsNeededToDraw = numIcons;
		}

		CMovement const& movement = movementStorage[it];
		float movementSpeed = movement.m_movementSpeed * movement.m_movementSpeedMultiplier * time.GetEntityTimeDilation();
		float distanceToGoal = scFlowField.m_toGoalFlowField.GetDistanceAtTileCoords(world.GetTileCoordsAtWorldPos(render.m_pos));

		instance.m_position = render.GetRenderPosition() + Vec2(0.f, 0.55f * render.m_renderRadius);
		instance.m_dimensions.x = 0.75f * render.m_renderRadius * 2.f;
		instance.m_dimensions.y = 0.0833f;
		instance.m_fireFraction = health.GetBurnSaturation();
		instance.m_poisonFraction = health.GetPoisonSaturationEstimate(movementSpeed, distanceToGoal);
		instance.m_healthFraction = health.GetHealthFraction();
		if (health.m_currentHealth >= health.m_maxHealth)
		{
			instance.m_iconMask |= s_healthBarHideBarFlag; // Set after counting icons, so it isn't counted as one
		}
		healthBarIBO.AddInstance(instance);
	}

	// Bind icons sprite sheet constants
	SpriteSheetConstants spriteSheetConstants;
	spriteSheetConstants.m_layout = healthBarIconsSpriteSheet->GetLayout();
	spriteSheetConstants.m_edgePadding = healthBarIconsSpriteSheet->GetEdgePadding();
	spriteSheetConstants.m_innerPadding = healthBarIconsSpriteSheet->GetInnerPadding();
	spriteSheetConstants.m_textureDims = healthBarIconsSpriteSheet->GetTextureDimensions();
	spriteSheetCbo->Update(spriteSheetConstants);
	renderer.BindConstantBuffer(scRenderer.m_spriteSheetConstantsBuffer, SpriteSheetConstants::GetSlot());

	// Bind icons texture and sampler settings
	healthBarIconsSpriteSheet->SetRendererState();

	// Bind health bar constants and shader
	renderer.BindConstantBuffer(scRenderer.m_healthBarConstantsBuffer, HealthBarRenderConstants::GetSlot());
	renderer.BindShader(healthBarShaderAsset->GetShaderID());

	// Draw 
	// 
	// Need to render 6 verts per icon plus 6 for the health bar itself. The entity with the max number of icons determines 
	// the vert count for all instances, and any extra verts are drawn at 0,0,0 for entities that dont have that many icons.
	int numVertsPerInstance = 6 + 6 * maxNumIconsNeededToDraw;
	renderer.DrawInstanced(numVertsPerInstance, *renderer.GetInstanceBuffer(scRenderer.m_healthBarInstanceBuffer));
}