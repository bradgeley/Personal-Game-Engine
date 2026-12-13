// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Assets/AssetID.h"
#include "Engine/Assets/SpriteAnimation.h"

class BinaryArchive;



//----------------------------------------------------------------------------------------------------------------------
struct PlayAnimationRequest
{
	Name	m_animGroupName			= Name::Invalid;
	int		m_priority				= 0;
	float	m_animSpeedMultiplier	= 1.f;
	bool	m_clearWhenFinished		= false; // if true, clears the anim request after its finished
	Vec2	m_direction				= Vec2::ZeroVector;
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

	PlayAnimationRequest m_pendingAnimRequest;			// Queued animation

	Name m_spriteSheetName;								// Name of the sprite sheet used for this entity
	Name m_defaultAnimationName;						// Name of the default animation to play. Defaults to s_defaultAnimName.

	AssetID m_gridSpriteSheet = AssetID::Invalid;		// Asset ID of the grid sprite sheet used for this animation
	SpriteAnimation m_animInstance;						// currently playing animation

	// Status effect animations
	AssetID m_statusEffectsSpriteSheet = AssetID::Invalid;	// Asset ID of the grid sprite sheet used for status effects

	SpriteAnimation m_burnInstance;						// currently playing burn animation
	SpriteAnimation m_hasteInstance;					// currently playing haste animation
	SpriteAnimation m_slowInstance;						// currently playing slow animation
};
