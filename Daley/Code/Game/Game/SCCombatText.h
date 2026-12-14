// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Math/Vec2.h"
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
enum class CombatTextType : int
{
	Physical,
	Poison,
	Burn,
	Count
};



//----------------------------------------------------------------------------------------------------------------------
// Damage of one type in one cell that hasn't been shown yet
//
struct CombatTextTotal
{
	float	m_damage				= 0.f;
	Vec2	m_posTimesDamage		= Vec2(0.f, 0.f);	// Divide by the damage to get the middle of what was hit
	float	m_secondsUntilReady		= 0.f;
	float	m_secondsSinceDamage	= 0.f;
};



//----------------------------------------------------------------------------------------------------------------------
struct CombatTextCell
{
	int				m_lookupIndex = -1;
	CombatTextTotal	m_totals[static_cast<int>(CombatTextType::Count)];
};



//----------------------------------------------------------------------------------------------------------------------
// SCCombatText
//
// A number per hit would be unreadable, because there can be thousands of enemies taking damage every frame. Instead the
// world is split into a grid of cells, and each cell adds up the damage in it, to show as one number every so often.
// The cells get bigger as the camera zooms out, so there's always about the same number of them on screen.
//
class SCCombatText
{
public:

	void AddDamage(CombatTextType type, Vec2 const& pos, float damage);
	void RemoveCell(int cellIndex); // Moves the last cell into its place
	void SetCellSize(float cellSize); // Forgets all damage if it's different
	void Clear();

public:

	std::vector<CombatTextCell>	m_cells;				// Only the cells with damage, or that showed some recently
	std::vector<int>			m_cellIndexByLookup;	// Position in the grid -> index into m_cells, or -1
	float						m_cellSize = 1.f;		// World units, at least 1 tile
	float						m_biggestRecentDamage = 0.f; // Of the numbers shown, shrinks over time
};
