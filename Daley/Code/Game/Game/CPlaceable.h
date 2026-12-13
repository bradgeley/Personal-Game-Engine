// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Math/IntVec2.h"
#include "Engine/Core/TagQuery.h"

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
};
