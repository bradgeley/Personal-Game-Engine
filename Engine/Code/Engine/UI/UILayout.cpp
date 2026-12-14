// Bradley Christensen - 2022-2026
#include "UILayout.h"
#include "Engine/Math/AABB2.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Math/Vec2.h"



//----------------------------------------------------------------------------------------------------------------------
AABB2 UILayout::Anchor(AABB2 const& container, Vec2 const& dims, Vec2 const& alignment, float padding /*= 0.f*/)
{
	float const maxOffsetX = (container.GetWidth() - dims.x) * 0.5f - padding;
	float const maxOffsetY = (container.GetHeight() - dims.y) * 0.5f - padding;
	Vec2 const center = container.GetCenter() + Vec2(alignment.x * maxOffsetX, alignment.y * maxOffsetY);
	return AABB2(center, dims.x * 0.5f, dims.y * 0.5f);
}



//----------------------------------------------------------------------------------------------------------------------
AABB2 UILayout::CutTop(AABB2& box, float height, float gap /*= 0.f*/)
{
	AABB2 piece = box;
	piece.mins.y = MathUtils::Max(box.maxs.y - height, box.mins.y);
	box.maxs.y = MathUtils::Max(piece.mins.y - gap, box.mins.y);
	return piece;
}



//----------------------------------------------------------------------------------------------------------------------
AABB2 UILayout::CutBottom(AABB2& box, float height, float gap /*= 0.f*/)
{
	AABB2 piece = box;
	piece.maxs.y = MathUtils::Min(box.mins.y + height, box.maxs.y);
	box.mins.y = MathUtils::Min(piece.maxs.y + gap, box.maxs.y);
	return piece;
}



//----------------------------------------------------------------------------------------------------------------------
AABB2 UILayout::CutLeft(AABB2& box, float width, float gap /*= 0.f*/)
{
	AABB2 piece = box;
	piece.maxs.x = MathUtils::Min(box.mins.x + width, box.maxs.x);
	box.mins.x = MathUtils::Min(piece.maxs.x + gap, box.maxs.x);
	return piece;
}



//----------------------------------------------------------------------------------------------------------------------
AABB2 UILayout::CutRight(AABB2& box, float width, float gap /*= 0.f*/)
{
	AABB2 piece = box;
	piece.mins.x = MathUtils::Max(box.maxs.x - width, box.mins.x);
	box.maxs.x = MathUtils::Max(piece.mins.x - gap, box.mins.x);
	return piece;
}



//----------------------------------------------------------------------------------------------------------------------
AABB2 UILayout::GetColumn(AABB2 const& row, int columnIndex, int numColumns, float gap /*= 0.f*/)
{
	float const columnWidth = (row.GetWidth() - gap * static_cast<float>(numColumns - 1)) / static_cast<float>(numColumns);

	AABB2 column = row;
	column.mins.x = row.mins.x + (columnWidth + gap) * static_cast<float>(columnIndex);
	column.maxs.x = column.mins.x + columnWidth;
	return column;
}
