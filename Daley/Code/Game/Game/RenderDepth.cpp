// Bradley Christensen - 2022-2026
#include "RenderDepth.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Math/MathUtils.h"
#include <cstring>



//----------------------------------------------------------------------------------------------------------------------
RenderLayer RenderDepth::GetRenderLayerByName(char const* name)
{
	if (strcmp(name, "unit") == 0)
	{
		return RenderLayer::Unit;
	}
	if (strcmp(name, "projectile") == 0)
	{
		return RenderLayer::Projectile;
	}
	ERROR_AND_DIE(StringUtils::StringF("Unknown render layer: %s", name).c_str());
}



//----------------------------------------------------------------------------------------------------------------------
int RenderDepth::GetUpdatedRow(int currentRow, float worldY)
{
	float rowPosition = (worldY - StaticWorldSettings::s_playableWorldMinsY) * StaticWorldSettings::s_oneOverTileWidth;
	if (currentRow != s_invalidRow)
	{
		float rowMins = static_cast<float>(currentRow) - s_rowStickiness;
		float rowMaxs = static_cast<float>(currentRow + 1) + s_rowStickiness;
		if (rowPosition >= rowMins && rowPosition <= rowMaxs)
		{
			return currentRow;
		}
	}
	return MathUtils::Clamp(MathUtils::FloorF(rowPosition), 0, StaticWorldSettings::s_playableWorldEndIndexY);
}
