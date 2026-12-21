// Bradley Christensen - 2022-2026
#pragma once
#include "TargetPriority.h"
#include "Engine/Math/IntVec2.h"
#include "Engine/Core/TagQuery.h"
#include <cstdint>

class BinaryArchive;



//----------------------------------------------------------------------------------------------------------------------
struct CPlaceable
{
public:

    CPlaceable() = default;
	explicit CPlaceable(void const* xmlElement);

    void Serialize(BinaryArchive& archive);

public:

	float m_costOfPurchase = 10.f;
	IntVec2 m_dims = IntVec2::OneVector;
	IntVec2 m_botLeftTile = IntVec2::ZeroVector;
	TagQuery m_tileTagQuery;
	TargetPriority m_targetPriority = TargetPriority::First; // Only matters for towers with a projectile or laser ability

	// A ghost was placed where only enemies were in the way. It does nothing and enemies walk through it, until STowerSpawner
	// can make it a real tower. Its tiles are occupied but not solid, which is how loading a save knows it's a ghost.
	bool m_isGhost = false;
	uint32_t m_blockedPathVersion = UINT32_MAX; // SCWorld::m_pathSolidnessVersion when this ghost was last found to block the path

	// A Random Flavor ghost: it's grey and its card says Random Flavor until it turns real. Otherwise selling ghosts for
	// a full refund would let you reroll until you got the flavor you wanted.
	bool m_isFlavorHidden = false;
};
