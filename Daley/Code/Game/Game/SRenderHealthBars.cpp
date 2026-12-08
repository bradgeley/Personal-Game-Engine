// Bradley Christensen - 2022-2026
#include "SRenderHealthBars.h"
#include "CHealth.h"
#include "CMovement.h"
#include "CRender.h"
#include "CTags.h"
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
// This list must match the order and count of the icons in the HealthBarIcons sprite sheet
//
constexpr int s_healthBarIconCount = 20;

enum class HealthBarIconBit : uint32_t
{
	Bulky = 1 << 0,
	Speedy = 1 << 1,
	Armored = 1 << 2,
	ColdBlooded = 1 << 3,
	IronStomach = 1 << 4,

	Protective = 1 << 5,
	Protected = 1 << 6,
	Hasty = 1 << 7,
	Hasted = 1 << 8,
	Slowing = 1 << 9,
	Slowed = 1 << 10,
	Fireman = 1 << 11,
	SuppressingBurn = 1 << 12,
	Doctor = 1 << 13,
	SuppressingPoison = 1 << 14,
	Healer = 1 << 15,
	BeingHealed = 1 << 16,

	HealBurn = 1 << 17,
	HealPoison = 1 << 18,
	HealVulnerability = 1 << 19,
};

// Not an icon: the top bit of the icon mask tells the shader to draw only the icons, not the bar (eg. at full health).
// Must match HIDE_BAR_FLAG in HealthBarShader.hlsl.
constexpr uint32_t s_healthBarHideBarFlag = 1u << 31;
static_assert(s_healthBarIconCount < 31, "Health bar icon bits would overlap the hide bar flag");

static std::array<Name, s_healthBarIconCount> GetHealthBarIconNames()
{
	static std::array<Name, s_healthBarIconCount> names = 
	{
		"Bulky",
		"Speedy",
		"Armored",
		"ColdBlooded",
		"IronStomach",

		"Protective",
		"Protected",
		"Hasty",
		"Hasted",
		"Slowing",
		"Slowed",
		"Fireman",
		"SuppressingBurn",
		"Doctor",
		"SuppressingPoison",
		"Healer",
		"BeingHealed",

		"HealBurn",
		"HealPoison",
		"HealVulnerability",
	};
	return names;
}	



//----------------------------------------------------------------------------------------------------------------------
void SRenderHealthBars::Startup()
{
	AddReadDependencies<CHealth, CRender, CMovement, CTags, CTime>();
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
	auto& tagsStorage = context.GetArrayStorageConst<CTags>();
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

	auto const& healthBarIconNames = GetHealthBarIconNames();

	int maxNumIconsNeededToDraw = 0;

	for (auto it = context.Iterate<CRender, CHealth, CMovement, CTags, CTime>(); it.IsValid(); ++it)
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
		instance.m_iconMask = 0;

		CTags const& tags = tagsStorage[it];
		for (int iconIndex = 0; iconIndex < s_healthBarIconCount; ++iconIndex)
		{
			Name const& iconTag = healthBarIconNames[iconIndex];
			if (tags.HasTag(iconTag))
			{
				instance.m_iconMask |= (1 << iconIndex);
			}
		}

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

		// Count set bits, not matches: a tag and a live state can set the same icon (e.g. Protected)
		int numIcons = 0;
		for (uint32_t mask = instance.m_iconMask; mask != 0; mask &= mask - 1)
		{
			++numIcons;
		}

		bool shouldShowHealthBar = (numIcons != 0 || health.m_currentHealth < health.m_maxHealth || health.GetBurnSaturation() > 0.f || health.GetPoisonSaturation() > 0.f);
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