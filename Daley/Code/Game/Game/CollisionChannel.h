// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Core/Name.h"
#include <cstdint>



//----------------------------------------------------------------------------------------------------------------------
enum class CollisionChannel : uint8_t
{
	NoCollision			= 0,
	Projectile			= 1,
	Enemy				= 2,
	Building			= 3,
	Puddle				= 4,

	Count				= 6,
};



//----------------------------------------------------------------------------------------------------------------------
// Which enemy lists in SCCollision an enemy is in. Every enemy is in All, and bosses, rares and magic enemies are also in
// their own layer, from CEnemy::m_rarity.
//
enum class EnemyLayer : uint8_t
{
	All,
	Boss,
	Rare,
	Magic,

	Count,
};



//----------------------------------------------------------------------------------------------------------------------
namespace CollisionChannelUtils
{
	CollisionChannel GetCollisionChannelByName(Name const& name);
	Name GetCollisionChannelName(CollisionChannel channel);
};
