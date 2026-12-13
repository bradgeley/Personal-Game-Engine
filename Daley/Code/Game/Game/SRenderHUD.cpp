// Bradley Christensen - 2022-2026
#include "SRenderHUD.h"
#include "CommonNames.h"
#include "EntityDef.h"
#include "SCCamera.h"
#include "SCRenderer.h"
#include "SCRunData.h"
#include "SCWaves.h"
#include "Engine/Assets/Font.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/VertexUtils.h"
#include "Engine/Renderer/Vertex_PCU.h"



//----------------------------------------------------------------------------------------------------------------------
void SRenderHUD::Startup()
{
	AddReadDependencies<SCCamera, SCRunData, SCWaves>();
	AddWriteDependencies<SCRenderer>();

	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();

	scRenderer.m_hudUntexturedVBO = renderer.MakeVertexBuffer<Vertex_PCU>();
	scRenderer.m_hudTextVBO = renderer.MakeVertexBuffer<Vertex_PCU>();
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderHUD::Shutdown() const
{
	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();

	if (scRenderer.m_hudUntexturedVBO != RendererUtils::InvalidID)
	{
		renderer.ReleaseVertexBuffer(scRenderer.m_hudUntexturedVBO);
	}
	if (scRenderer.m_hudTextVBO != RendererUtils::InvalidID)
	{
		renderer.ReleaseVertexBuffer(scRenderer.m_hudTextVBO);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderHUD::Run(SystemContext const& context) const
{
	// Read Dependencies
	SCRunData const& scRunData = context.GetSingletonConst<SCRunData>();
	RunData const& runData = *scRunData.m_data;
	SCCamera const& camera = context.GetSingletonConst<SCCamera>();
	SCWaves const& waves = context.GetSingletonConst<SCWaves>();
	
	// Write Dependencies
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();
	VertexBuffer& untexturedVerts = *renderer.GetVertexBuffer(scRenderer.m_hudUntexturedVBO);
	untexturedVerts.ClearVerts();
	VertexBuffer& textVerts = *renderer.GetVertexBuffer(scRenderer.m_hudTextVBO);
	textVerts.ClearVerts();

	scRenderer.m_hudMessageSecondsRemaining -= context.GetRealTimeDeltaSeconds();

	if (!scRenderer.m_isHudEnabled)
	{
		return;
	}

	Font const* font = renderer.GetDefaultFont();
	if (!font)
	{
		return;
	}

	AABB2 cameraBounds = camera.m_uiCamera.GetOrthoBounds2D();
	
	//------------------------------------------------------
	// Bottom left corner HUD
	//
	constexpr float hudTextSize = 30.f; // TODO: make configurable
	constexpr float expBarTextSize = 25.f; // TODO: make configurable
	constexpr float hudPadding = 20.f; // TODO: make configurable
	constexpr float hudLineSpacing = 0.25f; // TODO: make configurable

	{
		float gold = runData.GetFloatAttribute(AttributeNames::Gold, 0.f);
		float health = runData.GetFloatAttribute(AttributeNames::Health, 0.f);
		float maxHealth = runData.GetFloatAttribute(AttributeNames::MaxHealth, 0.f);
		float healthRegen = runData.GetFloatAttribute(AttributeNames::HealthRegen, 0.f);

		std::string hudText = StringUtils::StringF("Gold: %.2f\nHealth: %.2f/%.2f (+%.2f/s)\nIncome Timer (%.2f)\nWave %i/%i (%.2f)",
												   gold, health, maxHealth, healthRegen,
												   runData.m_incomeIntervalSecondsRemaining, waves.m_currentWaveIndex, static_cast<int>(waves.m_waves.size()),
												   waves.m_waveTimer.GetRemainingSeconds());

		Vec2 hudTextDims = font->GetTextDims(hudTextSize, hudLineSpacing, hudText);

		ExperienceLevelData levelData = runData.GetCurrentLevelData();

		std::string experienceBarText;
		if (levelData.m_isMaxLevel)
		{
			experienceBarText = StringUtils::StringF("Level %i", levelData.m_level);
		}
		else
		{
			experienceBarText = StringUtils::StringF("Level %i (%.2f%%)", levelData.m_level, levelData.m_percentIntoLevel * 100.f);
		}

		Vec2 experienceBarDims = Vec2(hudTextDims.x, 40.f);

		AABB2 hudBounds = AABB2(Vec2(0.f, 0.f), Vec2(hudTextDims.x, hudTextDims.y + experienceBarDims.y));
		hudBounds.ExpandBy(hudPadding);
		hudBounds.Translate(Vec2(hudPadding, hudPadding));
		VertexUtils::AddVertsForAABB2(untexturedVerts, hudBounds, Rgba8(0, 0, 0, 128));

		AABB2 experienceBarBackgroundBounds = AABB2(hudBounds.GetTopLeft() + Vec2(hudPadding, -experienceBarDims.y - hudPadding), hudBounds.maxs + Vec2(-hudPadding, -hudPadding));
		VertexUtils::AddVertsForAABB2(untexturedVerts, experienceBarBackgroundBounds, Rgba8::DarkGray);
		AABB2 experienceBarForegroundBounds = experienceBarBackgroundBounds;
		experienceBarForegroundBounds.maxs.x = experienceBarBackgroundBounds.mins.x + experienceBarBackgroundBounds.GetWidth() * levelData.m_percentIntoLevel;
		VertexUtils::AddVertsForAABB2(untexturedVerts, experienceBarForegroundBounds, Rgba8::DarkGreen);

		font->AddVertsForAlignedText2D(textVerts, hudBounds.GetBottomRight() + Vec2(-hudPadding, hudPadding), Vec2(-1.f, 1.f), hudTextSize, hudText, Rgba8::White, hudLineSpacing);
		font->AddVertsForAlignedText2D(textVerts, experienceBarBackgroundBounds.GetCenter(), Vec2::ZeroVector, expBarTextSize, experienceBarText, Rgba8::White, hudLineSpacing);
	}
	//------------------------------------------------------

	//------------------------------------------------------
	// Top Left corner HUD
	//
	{
		std::string placeableTowerText = "Placeable Towers";
		for (auto& placeTower : runData.m_placeableTowers)
		{
			if (placeTower.m_flavorName != Name::Invalid)
			{
				placeableTowerText += StringUtils::StringF("\n(%c) - %s : %.0f gold", placeTower.m_hotkey, placeTower.m_flavorName.ToCStr(), placeTower.m_cost);
			}
			else if (placeTower.m_towerName != Name::Invalid)
			{
				placeableTowerText += StringUtils::StringF("\n(%c) - %s : %.0f gold", placeTower.m_hotkey, placeTower.m_towerName.ToCStr(), placeTower.m_cost);
			}
		}
		Vec2 topLeftHUDTextDims = font->GetTextDims(hudTextSize, hudLineSpacing, placeableTowerText);

		AABB2 topLeftHUDBounds = AABB2(Vec2(0.f, cameraBounds.maxs.y - topLeftHUDTextDims.y), Vec2(topLeftHUDTextDims.x, cameraBounds.maxs.y));
		topLeftHUDBounds.mins.y -= hudPadding * 2.f;
		topLeftHUDBounds.maxs.x += hudPadding * 2.f;
		VertexUtils::AddVertsForAABB2(untexturedVerts, topLeftHUDBounds, Rgba8(0, 0, 0, 128));
		font->AddVertsForAlignedText2D(textVerts, topLeftHUDBounds.GetBottomRight() + Vec2(-hudPadding, hudPadding), Vec2(-1.f, 1.f), hudTextSize, placeableTowerText, Rgba8::White, hudLineSpacing);
	}
	//------------------------------------------------------

	//------------------------------------------------------
	// Top Right corner HUD
	//
	{
		std::string topRightHUDText = StringUtils::StringF("Game Speed: %.2fx (+/-)", runData.m_currentTimeDilation);
		Vec2 topRightHUDTextDims = font->GetTextDims(hudTextSize, hudLineSpacing, topRightHUDText);
		AABB2 topRightHUDBounds = AABB2(Vec2(cameraBounds.maxs.x - topRightHUDTextDims.x, cameraBounds.maxs.y - topRightHUDTextDims.y), cameraBounds.maxs);
		topRightHUDBounds.mins.y -= hudPadding * 2.f;
		topRightHUDBounds.mins.x -= hudPadding * 2.f;
		VertexUtils::AddVertsForAABB2(untexturedVerts, topRightHUDBounds, Rgba8(0, 0, 0, 128));
		font->AddVertsForAlignedText2D(textVerts, topRightHUDBounds.GetBottomRight() + Vec2(-hudPadding, hudPadding), Vec2(-1.f, 1.f), hudTextSize, topRightHUDText, Rgba8::White, hudLineSpacing);
	}
	//------------------------------------------------------

	//------------------------------------------------------
	// Bottom Center HUD
	//
	{
		int numModifierChoices = runData.GetIntAttribute(AttributeNames::ModifierChoices);
		if (numModifierChoices > 0)
		{
			std::string bottomCenterHUDText = StringUtils::StringF("%i modifier choice(s) remaining", numModifierChoices);
			std::string bottomCenterLabelText = "(M)";
			Vec2 bottomCenterHUDTextDims = font->GetTextDims(hudTextSize, hudLineSpacing, bottomCenterHUDText);
			AABB2 bottomCenterHUDBounds = AABB2(Vec2(cameraBounds.GetCenter().x - bottomCenterHUDTextDims.x / 2.f, 0.f), Vec2(cameraBounds.GetCenter().x + bottomCenterHUDTextDims.x / 2.f, bottomCenterHUDTextDims.y));
			bottomCenterHUDBounds.mins -= Vec2(hudPadding * 2.f, 0.f);
			bottomCenterHUDBounds.maxs += Vec2(hudPadding, hudPadding);
			bottomCenterHUDBounds.mins.x -= font->GetTextDims(hudTextSize, hudLineSpacing, bottomCenterLabelText).x;
			VertexUtils::AddVertsForAABB2(untexturedVerts, bottomCenterHUDBounds, Rgba8(0, 0, 0, 128));
			Rgba8 textColor = Rgba8::White;
			float t = static_cast<float>(context.GetRealTimeSeconds());
			float sinT = MathUtils::SinDegrees(360.f * t);
			float rangeMappedSinT = MathUtils::RangeMap(sinT, -1.f, 1.f, 0.5f, 1.f);
			textColor.a = static_cast<unsigned char>(rangeMappedSinT * 255.f);
			font->AddVertsForAlignedText2D(textVerts, bottomCenterHUDBounds.GetCenter() + Vec2(hudPadding, 0.f), Vec2(0.f, 0.f), hudTextSize, bottomCenterHUDText, textColor, hudLineSpacing);
			font->AddVertsForAlignedText2D(textVerts, bottomCenterHUDBounds.GetCenterLeft() + Vec2(hudPadding * 0.5f, 0.f), Vec2(1.f, 0.f), hudTextSize, bottomCenterLabelText, Rgba8::White, hudLineSpacing);
		}
	}
	//------------------------------------------------------

	//------------------------------------------------------
	// Top Center message
	//
	if (scRenderer.m_hudMessageSecondsRemaining > 0.f)
	{
		constexpr float messageTextSize = 40.f;
		constexpr float messageFadeSeconds = 0.5f;
		float opacity = MathUtils::Min(scRenderer.m_hudMessageSecondsRemaining / messageFadeSeconds, 1.f);

		Vec2 messageTextDims = font->GetTextDims(messageTextSize, hudLineSpacing, scRenderer.m_hudMessage);
		Vec2 messageBoundsDims = messageTextDims + Vec2(hudPadding, hudPadding) * 2.f;
		Vec2 messageBoundsTopCenter = cameraBounds.GetTopCenter();
		AABB2 messageBounds = AABB2(messageBoundsTopCenter - Vec2(messageBoundsDims.x * 0.5f, messageBoundsDims.y), messageBoundsTopCenter + Vec2(messageBoundsDims.x * 0.5f, 0.f));
		VertexUtils::AddVertsForAABB2(untexturedVerts, messageBounds, Rgba8(0, 0, 0, static_cast<uint8_t>(128.f * opacity)));

		Rgba8 messageTint = scRenderer.m_hudMessageTint;
		messageTint.a = static_cast<uint8_t>(255.f * opacity);
		font->AddVertsForAlignedText2D(textVerts, messageBounds.GetCenter(), Vec2::ZeroVector, messageTextSize, scRenderer.m_hudMessage, messageTint, hudLineSpacing);
	}
	//------------------------------------------------------

	renderer.BeginCamera(&camera.m_uiCamera);

	renderer.BindTexture();
	renderer.BindShader();
	renderer.DrawVertexBuffer(scRenderer.m_hudUntexturedVBO);

	font->SetRendererState(renderer);
	renderer.DrawVertexBuffer(scRenderer.m_hudTextVBO);
}