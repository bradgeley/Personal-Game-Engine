// Bradley Christensen - 2022-2026
#pragma once
#include "WorldSettings.h"
#include <cstdint>



//----------------------------------------------------------------------------------------------------------------------
// Higher depth = deeper into screen = background
// Lower depth = closer to camera = foreground
// Health bars, floating text and UI draw over all of these, at depth 0
//
namespace RenderDepth
{
	constexpr float s_world				= 1.f;
	constexpr float s_groundEffects		= 0.95f;	// Puddles, AoE, auras, burn. All at one depth on purpose: they are see-through, so at different depths one could hide another instead of blending
	constexpr float s_maxUnit			= 0.9f;		// Towers and enemies, by row
	constexpr float s_minUnit			= 0.3f;
	constexpr float s_statusOverlay		= 0.25f;	// Haste and slow sprites
	constexpr float s_maxProjectile		= 0.2f;		// By row
	constexpr float s_minProjectile		= 0.1f;
	constexpr float s_lasers			= 0.05f;

	constexpr int   s_invalidRow		= -1;
	constexpr float s_rowStickiness		= 0.15f;	// In tiles. How far past the edge of its row something has to get before it changes rows
}



//----------------------------------------------------------------------------------------------------------------------
// Layers that sprite entities can be in. Within a layer, depth only depends on the tile row: higher rows are further back.
//
enum class RenderLayer : uint8_t
{
	Unit,
	Projectile,
};



//----------------------------------------------------------------------------------------------------------------------
namespace RenderDepth
{
	RenderLayer GetRenderLayerByName(char const* name);

	// Keeps the current row until worldY is clearly outside of it, so walking along the edge between 2 rows doesn't flip back and forth
	int GetUpdatedRow(int currentRow, float worldY);

	// Defined here so it can be inlined: it runs for every rendered entity every frame
	inline float GetDepthForRow(RenderLayer layer, int row)
	{
		float minDepth = (layer == RenderLayer::Projectile) ? s_minProjectile : s_minUnit;
		float maxDepth = (layer == RenderLayer::Projectile) ? s_maxProjectile : s_maxUnit;
		return minDepth + (maxDepth - minDepth) * static_cast<float>(row) / static_cast<float>(StaticWorldSettings::s_playableWorldEndIndexY);
	}
}
