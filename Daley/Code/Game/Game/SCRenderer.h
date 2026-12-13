// Bradley Christensen - 2022-2025
#pragma once
#include "Engine/Assets/AssetID.h"
#include "Engine/Core/Name.h"
#include "Engine/Renderer/RendererUtils.h"
#include "Engine/Renderer/Rgba8.h"
#include <string>
#include <unordered_map>
#include <vector>



class GridSpriteSheet;
class InstanceBuffer;
class Renderer;



//----------------------------------------------------------------------------------------------------------------------
// A sprite sheet used this frame, and the instance buffer its entities are added to
//
struct SpriteSheetBatch
{
	AssetID m_sheetID						= AssetID::Invalid;
	GridSpriteSheet const* m_spriteSheet	= nullptr; // null if not loaded yet
	InstanceBuffer* m_ibo					= nullptr;
};



//----------------------------------------------------------------------------------------------------------------------
class SCRenderer
{
public:

	Renderer const* GetRenderer() const		{ return m_renderer; }
	Renderer* GetRenderer()					{ return m_renderer; }
	void SetRenderer(Renderer* renderer)	{ m_renderer = renderer; }

public:

	AssetID m_spriteShaderAsset						= AssetID::Invalid;				// Owned by SRenderEntities
	AssetID m_swirlShaderAsset						= AssetID::Invalid;				// Owned by SRenderSwirls
	AssetID m_worldShaderAsset						= AssetID::Invalid;				// Owned by SRenderWorld
	AssetID m_healthBarShaderAsset					= AssetID::Invalid;				// Owned by SRenderUI
	AssetID m_discShaderAsset						= AssetID::Invalid;				// Owned by SRenderDiscs
	AssetID m_iconsSpriteSheet						= AssetID::Invalid;				// Owned by SRenderUI
	AssetID m_healthBarIconsSpriteSheet				= AssetID::Invalid;				// Owned by SRenderHealthBars
	AssetID m_statusEffectsSpriteSheet				= AssetID::Invalid;				// Owned by SVisualEffects

	ConstantBufferID m_spriteSheetConstantsBuffer	= RendererUtils::InvalidID;		// Owned by SRenderEntities
	ConstantBufferID m_flavorConstantsBuffer		= RendererUtils::InvalidID;		// Owned by SRenderSwirls
	ConstantBufferID m_lightingConstantsBuffer		= RendererUtils::InvalidID;		// Owned by SLighting
	ConstantBufferID m_staticWorldConstantsBuffer	= RendererUtils::InvalidID;		// Owned by SRenderWorld
	ConstantBufferID m_healthBarConstantsBuffer		= RendererUtils::InvalidID;		// Owned by SRenderUI
	ConstantBufferID m_discConstantsBuffer			= RendererUtils::InvalidID;		// Owned by SRenderDiscs

	InstanceBufferID m_healthBarInstanceBuffer		= RendererUtils::InvalidID;		// Owned by SRenderUI
	InstanceBufferID m_iconsInstanceBuffer			= RendererUtils::InvalidID;		// Owned by SRenderUI
	InstanceBufferID m_discInstanceBuffer			= RendererUtils::InvalidID;		// Owned by SRenderDiscs
	InstanceBufferID m_swirlInstanceBuffer			= RendererUtils::InvalidID;		// Owned by SRenderSwirls

	VertexBufferID m_immediateVBO					= RendererUtils::InvalidID;		// Owned by SRenderUI
	VertexBufferID m_laserVBO						= RendererUtils::InvalidID;		// Owned by SRenderAbilities

	VertexBufferID m_popupOverlayBackgroundVBO		= RendererUtils::InvalidID;		// Owned by SRenderPopupOverlay
	VertexBufferID m_popupOverlayTextVBO			= RendererUtils::InvalidID;		// Owned by SRenderPopupOverlay

	bool m_isHudEnabled								= true;
	VertexBufferID m_hudUntexturedVBO				= RendererUtils::InvalidID;		// Owned by SRenderHUD
	VertexBufferID m_hudTextVBO						= RendererUtils::InvalidID;		// Owned by SRenderHUD

	// Shown at the top of the HUD until the time runs out. Set all three to show a message.
	std::string m_hudMessage;
	Rgba8 m_hudMessageTint							= Rgba8::White;
	float m_hudMessageSecondsRemaining				= 0.f;							// Real time, so it goes away while paused too

	std::unordered_map<AssetID, InstanceBufferID> m_instancesPerSpriteSheet;		// Owned by SRenderEntities
	std::vector<SpriteSheetBatch> m_spriteSheetBatchesThisFrame;					// Owned by SRenderEntities: rebuilt every frame, since cached sheet pointers can go stale on reload
	VertexBufferID m_modSelectionSpriteVBO				= RendererUtils::InvalidID;		// Owned by SRenderModSelection
	VertexBufferID m_modSelectionSecondarySpriteVBO		= RendererUtils::InvalidID;		// Owned by SRenderModSelection
	std::unordered_map<Name, AssetID> m_modSelectionSpriteSheets;				// Owned by SRenderModSelection: one ref per card sprite sheet, released on Shutdown

private:

	Renderer* m_renderer = nullptr;
};