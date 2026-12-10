// Bradley Christensen - 2022-2026
#pragma once



//----------------------------------------------------------------------------------------------------------------------
// A tile in the flow field generation open list: its index in the world grid, and its distance for sorting.
//
class FlowGenerationCoords
{
public:

	FlowGenerationCoords(int tileIndex, float distance);

public:

	int m_tileIndex = 0;
	float m_distance = 0.f;

	// Intentionally inverted < operator for use in std::priority_queue, which is a max-heap by default. We want a min-heap.
	bool operator<(FlowGenerationCoords const& rhs) const { return m_distance > rhs.m_distance; }
};

