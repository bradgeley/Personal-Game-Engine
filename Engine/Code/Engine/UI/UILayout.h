// Bradley Christensen - 2022-2026
#pragma once



struct AABB2;
struct Vec2;



//----------------------------------------------------------------------------------------------------------------------
// UI Layout
//
// Functions for dividing the screen into boxes. Y is up, like everything else in the engine.
//
// The Cut functions slice a piece off one side of a box, return the piece, and shrink the box to what's left. So a column
// of buttons is just calling CutTop on the same box over and over. The gap is space thrown away between the two.
//
namespace UILayout
{
	// Places a box of the given size in the container. Alignment is -1 (left/bottom) to 1 (right/top), same as Font::AlignTopLeft etc
	AABB2 Anchor(AABB2 const& container, Vec2 const& dims, Vec2 const& alignment, float padding = 0.f);

	// Never cut more than what's left
	AABB2 CutTop(AABB2& box, float height, float gap = 0.f);
	AABB2 CutBottom(AABB2& box, float height, float gap = 0.f);
	AABB2 CutLeft(AABB2& box, float width, float gap = 0.f);
	AABB2 CutRight(AABB2& box, float width, float gap = 0.f);

	// One of several equal boxes side by side, 0 is the left one
	AABB2 GetColumn(AABB2 const& row, int columnIndex, int numColumns, float gap = 0.f);
}
