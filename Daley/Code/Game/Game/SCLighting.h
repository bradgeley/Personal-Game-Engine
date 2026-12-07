// Bradley Christensen - 2022-2026
#pragma once
#include <vector>



class Chunk;



//----------------------------------------------------------------------------------------------------------------------
class SCLighting
{
public:

	bool m_isLightingEnabled = true;

	// Tile indices waiting for SLighting to recompute their light. A tile is in here exactly when its Lighting_Dirty
	// flag is set, which is what keeps it from being added twice. Cleared after each run but keeps its capacity, so
	// it stops allocating once it has grown to fit (an unordered_set allocated a node for every insert).
	std::vector<int> m_dirtyLightingQueue;
};
