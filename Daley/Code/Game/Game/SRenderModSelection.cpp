// Bradley Christensen - 2022-2026
#include "SRenderModSelection.h"
#include "EntityDef.h"
#include "SCAssetManager.h"
#include "SCCamera.h"
#include "SCRenderer.h"
#include "SCRunData.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/Font.h"
#include "Engine/Assets/GridSpriteSheet.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/VertexUtils.h"
#include "Engine/Renderer/Vertex_PCU.h"



//----------------------------------------------------------------------------------------------------------------------
void SRenderModSelection::Startup()
{
	AddReadDependencies<SCCamera, SCRunData>();
	AddWriteDependencies<SCAssetManager, SCRenderer>();

	// Draws the card backgrounds and text with the HUD vertex buffers, which SRenderHUD makes and releases.
	// The card sprites get their own buffers, made once here instead of every card every frame.
	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();
	scRenderer.m_modSelectionSpriteVBO = renderer.MakeVertexBuffer<Vertex_PCU>();
	scRenderer.m_modSelectionSecondarySpriteVBO = renderer.MakeVertexBuffer<Vertex_PCU>();
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderModSelection::Shutdown() const
{
	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();
	renderer.ReleaseVertexBuffer(scRenderer.m_modSelectionSpriteVBO);
	renderer.ReleaseVertexBuffer(scRenderer.m_modSelectionSecondarySpriteVBO);

	SCAssetManager& scAssetManager = g_ecs->GetSingleton<SCAssetManager>();
	AssetManager& assetManager = *scAssetManager.GetAssetManager();

	for (auto const& [name, assetID] : scRenderer.m_modSelectionSpriteSheets)
	{
		assetManager.Release(assetID);
	}
	scRenderer.m_modSelectionSpriteSheets.clear();
}



//----------------------------------------------------------------------------------------------------------------------
// Loads a card sprite sheet once and keeps its ref until Shutdown, instead of adding a ref every frame
static GridSpriteSheet const* GetCardSpriteSheet(SCRenderer& scRenderer, AssetManager& assetManager, Name spriteSheetName)
{
	auto it = scRenderer.m_modSelectionSpriteSheets.find(spriteSheetName);
	if (it == scRenderer.m_modSelectionSpriteSheets.end())
	{
		AssetID assetID = assetManager.LoadSynchronous<GridSpriteSheet>(spriteSheetName);
		it = scRenderer.m_modSelectionSpriteSheets.emplace(spriteSheetName, assetID).first;
	}
	return assetManager.Get<GridSpriteSheet>(it->second);
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderModSelection::Run(SystemContext const& context) const
{
	// Read Dependencies
	SCRunData const& scRunData = context.GetSingletonConst<SCRunData>();
	RunData const& runData = *scRunData.m_data;

	if (!runData.m_wantsModifierChoice)
	{
		return;
	}

	SCAssetManager& scAssetManager = context.GetSingleton<SCAssetManager>();
	AssetManager& assetManager = *scAssetManager.GetAssetManager();

	SCCamera const& camera = context.GetSingletonConst<SCCamera>();
	
	// Write Dependencies
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();
	VertexBuffer& untexturedVerts = *renderer.GetVertexBuffer(scRenderer.m_hudUntexturedVBO);
	untexturedVerts.ClearVerts();
	VertexBuffer& textVerts = *renderer.GetVertexBuffer(scRenderer.m_hudTextVBO);
	textVerts.ClearVerts();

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
	// Render Options
	//
	constexpr float cardScreenHeightPercentage = 0.7f;
	constexpr float cardAspect = 0.667f;
	constexpr float cardSpacing = 20.f;
	float cardHeight = cameraBounds.GetHeight() * cardScreenHeightPercentage;
	Vec2 cardDims = Vec2(cardHeight * cardAspect, cardHeight);
	int numCards = runData.m_numActiveModifierChoices;

	renderer.BeginCamera(&camera.m_uiCamera);

	for (int cardIndex = 0; cardIndex < numCards; ++cardIndex)
	{
		RunModifierDef const* modifierDef = runData.m_modifierChoices[cardIndex];
		if (!modifierDef)
		{
			continue;
		}

		RunModifier const* activeMod = nullptr;
		for (auto& mod : runData.m_activeRunModifiers)
		{
			if (mod->m_def.m_name == modifierDef->m_name)
			{
				modifierDef = &mod->m_def;
				activeMod = mod;
				break;
			}
		}

		std::string cardTitle = modifierDef->m_displayData.m_displayName.ToString();
		std::string cardText = "";
		cardText += "\n";
		if (activeMod)
		{
			activeMod->GetDescription(cardText);
		}
		else
		{
			modifierDef->GetDescription(cardText);
		}

		VertexBufferID spriteVBO = scRenderer.m_modSelectionSpriteVBO;
		VertexBuffer& spriteVboRef = *renderer.GetVertexBuffer(spriteVBO);
		spriteVboRef.ClearVerts();
		VertexBufferID secondarySpriteVBO = scRenderer.m_modSelectionSecondarySpriteVBO;
		VertexBuffer& secondarySpriteVboRef = *renderer.GetVertexBuffer(secondarySpriteVBO);
		secondarySpriteVboRef.ClearVerts();

		Vec2 cardTextDims = font->GetTextDims(30.f, 5.f, cardText.c_str());
		Vec2 cardPos = Vec2(cameraBounds.GetCenter().x - (numCards * (cardDims.x + cardSpacing)) / 2.f + (cardIndex * (cardDims.x + cardSpacing)), cameraBounds.GetCenter().y);
		AABB2 cardBounds = AABB2(cardPos, cardPos + cardDims);
		cardBounds.Translate(Vec2(0.f, -cardDims.y / 2.f));

		VertexUtils::AddVertsForAABB2(untexturedVerts, cardBounds, Rgba8(0, 0, 0, 128));
		renderer.BindTexture();
		renderer.BindShader();
		renderer.DrawVertexBuffer(untexturedVerts);

		// Main Sprite
		GridSpriteSheet const* spriteSheet = GetCardSpriteSheet(scRenderer, assetManager, modifierDef->m_displayData.m_spriteSheet);
		ASSERT_OR_DIE(spriteSheet != nullptr, "SRenderModSelection::Run - Failed to load sprite sheet for run modifier: " + modifierDef->m_displayData.m_spriteSheet.ToString());

		SpriteAnimationDef const* animDef = spriteSheet->GetAnimationDef(modifierDef->m_displayData.m_anim);
		ASSERT_OR_DIE(animDef != nullptr, "SRenderModSelection::Run - Failed to find animation in sprite sheet for run modifier: " + modifierDef->m_displayData.m_anim.ToString());
		SpriteAnimation anim = animDef->MakeAnimInstance();

		AABB2 spriteUVs = spriteSheet->GetSpriteUVs(anim.GetCurrentSpriteIndex());
		float spriteAspect = spriteSheet->GetSpriteAspect();
		Vec2 spriteDims = 0.4f * Vec2(cardDims.x, cardDims.x / spriteAspect);
		AABB2 spriteBounds = AABB2(cardBounds.GetCenter() - spriteDims / 2.f, cardBounds.GetCenter() + spriteDims / 2.f);
		VertexUtils::AddVertsForAABB2(spriteVboRef, spriteBounds, modifierDef->m_displayData.m_tint, spriteUVs);

		spriteSheet->SetRendererState();
		renderer.DrawVertexBuffer(spriteVBO);

		// Secondary Sprite (optional)
		if (modifierDef->m_secondaryDisplayData.m_spriteSheet != Name::Invalid)
		{
			GridSpriteSheet const* secondarySpriteSheet = GetCardSpriteSheet(scRenderer, assetManager, modifierDef->m_secondaryDisplayData.m_spriteSheet);
			if (secondarySpriteSheet)
			{
				SpriteAnimationDef const* secondaryAnimDef = secondarySpriteSheet->GetAnimationDef(modifierDef->m_secondaryDisplayData.m_anim);
				ASSERT_OR_DIE(secondaryAnimDef != nullptr, "SRenderModSelection::Run - Failed to find secondary animation in sprite sheet for run modifier: " + modifierDef->m_secondaryDisplayData.m_anim.ToString());

				SpriteAnimation secondaryAnim = secondaryAnimDef->MakeAnimInstance();
				AABB2 secondarySpriteUVs = secondarySpriteSheet->GetSpriteUVs(secondaryAnim.GetCurrentSpriteIndex());
				float secondarySpriteAspect = secondarySpriteSheet->GetSpriteAspect();
				Vec2 secondarySpriteDims = 0.5f * Vec2(spriteDims.x, spriteDims.x / secondarySpriteAspect);
				Vec2 secondarySpritePos = spriteBounds.maxs - spriteBounds.GetDimensions() * 0.25f;
				AABB2 secondarySpriteBounds = AABB2(secondarySpritePos - secondarySpriteDims / 2.f, secondarySpritePos + secondarySpriteDims / 2.f);
				VertexUtils::AddVertsForAABB2(secondarySpriteVboRef, secondarySpriteBounds, modifierDef->m_secondaryDisplayData.m_tint, secondarySpriteUVs);

				secondarySpriteSheet->SetRendererState();
				renderer.DrawVertexBuffer(secondarySpriteVBO);
			}
		}

		std::string buttonText = StringUtils::StringF("Press %d to select", cardIndex + 1);
		float currentTime = context.GetRealTimeSeconds();
		float alpha = 0.5f * (1.f + MathUtils::SinDegrees(360.f * currentTime));
		Rgba8 buttonColor = Rgba8(255, 255, 255, (unsigned char) (alpha * 255.f));

		font->AddVertsForAlignedText2D(textVerts, spriteBounds.GetTopCenter() + Vec2(0.f, 10.f), Vec2(0.f, 1.f), 30.f, cardTitle.c_str(), Rgba8::White, 0.5f);
		font->AddVertsForAlignedText2D(textVerts, spriteBounds.GetBottomCenter() + Vec2(0.f, -10.f), Vec2(0.f, -1.f), 30.f, cardText.c_str(), Rgba8::White, 0.5f);
		font->AddVertsForAlignedText2D(textVerts, cardBounds.GetBottomCenter() + Vec2(0.f, 10.f), Vec2(0.f, 1.f), 30.f, buttonText.c_str(), buttonColor, 0.5f);

		font->SetRendererState(renderer);
		renderer.DrawVertexBuffer(scRenderer.m_hudTextVBO);

		textVerts.ClearVerts();
		untexturedVerts.ClearVerts();
		spriteVboRef.ClearVerts();
		secondarySpriteVboRef.ClearVerts();
	}
}