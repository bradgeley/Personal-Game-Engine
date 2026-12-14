// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Assets/AssetID.h"
#include "Engine/Assets/SpriteAnimation.h"
#include <cstdint>

class BinaryArchive;



//----------------------------------------------------------------------------------------------------------------------
enum class PlayAnimationFlags : uint8_t
{
	ClearWhenFinished			= 1 << 0, // Clears the anim request after it's finished
};



//----------------------------------------------------------------------------------------------------------------------
struct PlayAnimationRequest
{
public:

	bool GetClearWhenFinished() const;
	void SetClearWhenFinished(bool clearWhenFinished);

public:

	Name	m_animGroupName			= Name::Invalid;
	int		m_priority				= 0;
	float	m_animSpeedMultiplier	= 1.f;
	Vec2	m_direction				= Vec2::ZeroVector;
	float	m_startTimeSeconds		= -1.f; // SCTime's time. If it starts playing later than this (e.g. after loading a save), it skips ahead. -1 plays from the beginning.
	uint8_t	m_flags					= 0;
};



//----------------------------------------------------------------------------------------------------------------------
enum class SpriteRenderStyle
{
	Sprite,
	Swirl,
};



//----------------------------------------------------------------------------------------------------------------------
struct CAnimation
{
public:

    CAnimation() = default;
	explicit CAnimation(void const* xmlElement);
	~CAnimation();

	// m_gridSpriteSheet holds a ref, so copies don't share it: the copy starts with no sprite sheet and SAnimation
	// loads its own. Assigning over a component (ECS Destroy does slot = CAnimation()) releases the old ref first.
	CAnimation(CAnimation const& other);
	CAnimation& operator=(CAnimation const& other);

	bool PlayAnimation(PlayAnimationRequest const& request, bool force = false);

    void Serialize(BinaryArchive& archive);

public:

	SpriteRenderStyle m_renderStyle = SpriteRenderStyle::Sprite;
	Vec2 m_swirlOffset;									// Moves the center of the swirl away from the center of the sprite, as a fraction of the sprite size. +x is the sprite's right, before rotation

	PlayAnimationRequest m_pendingAnimRequest;			// Queued animation

	Name m_spriteSheetName;								// Name of the sprite sheet used for this entity
	Name m_defaultAnimationName;						// Name of the default animation to play. Defaults to s_defaultAnimName.

	AssetID m_gridSpriteSheet = AssetID::Invalid;		// Asset ID of the grid sprite sheet used for this animation
	SpriteAnimation m_animInstance;						// currently playing animation

	// Status effect animations. Their sprite sheet is SCRenderer::m_statusEffectsSpriteSheet.
	SpriteAnimation m_burnInstance;						// currently playing burn animation
	SpriteAnimation m_hasteInstance;					// currently playing haste animation
	SpriteAnimation m_slowInstance;						// currently playing slow animation
};
