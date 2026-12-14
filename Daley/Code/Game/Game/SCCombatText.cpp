// Bradley Christensen - 2022-2026
#include "SCCombatText.h"
#include "GameCommon.h"
#include "WorldSettings.h"
#include "Engine/Math/MathUtils.h"



//----------------------------------------------------------------------------------------------------------------------
void SCCombatText::AddDamage(CombatTextType type, Vec2 const& pos, float damage)
{
	if (damage <= 0.f)
	{
		return;
	}

	if (m_cellIndexByLookup.empty())
	{
		m_cellIndexByLookup.assign(StaticWorldSettings::s_numTilesInWorld, -1); // Enough for the smallest cells
	}

	int cellX = static_cast<int>((pos.x - StaticWorldSettings::s_worldMinsX) / m_cellSize);
	int cellY = static_cast<int>((pos.y - StaticWorldSettings::s_worldMinsY) / m_cellSize);
	cellX = MathUtils::Clamp(cellX, 0, StaticWorldSettings::s_numTilesInRowMinusOne);
	cellY = MathUtils::Clamp(cellY, 0, StaticWorldSettings::s_numTilesInRowMinusOne);
	int const lookupIndex = cellY * StaticWorldSettings::s_numTilesInRow + cellX;

	int& cellIndex = m_cellIndexByLookup[lookupIndex];
	if (cellIndex == -1)
	{
		cellIndex = static_cast<int>(m_cells.size());
		m_cells.emplace_back().m_lookupIndex = lookupIndex;
	}

	CombatTextTotal& total = m_cells[cellIndex].m_totals[static_cast<int>(type)];
	if (type != CombatTextType::Physical && total.m_damage == 0.f && total.m_secondsUntilReady <= 0.f)
	{
		// Hits show right away, but the first frame of poison or burn would be a tiny number
		total.m_secondsUntilReady = StaticGameSettings::s_combatTextInterval;
	}

	total.m_damage += damage;
	total.m_posTimesDamage += pos * damage;
	total.m_secondsSinceDamage = 0.f;
}



//----------------------------------------------------------------------------------------------------------------------
void SCCombatText::RemoveCell(int cellIndex)
{
	m_cellIndexByLookup[m_cells[cellIndex].m_lookupIndex] = -1;

	int const lastIndex = static_cast<int>(m_cells.size()) - 1;
	if (cellIndex != lastIndex)
	{
		m_cells[cellIndex] = m_cells[lastIndex];
		m_cellIndexByLookup[m_cells[cellIndex].m_lookupIndex] = cellIndex;
	}
	m_cells.pop_back();
}



//----------------------------------------------------------------------------------------------------------------------
void SCCombatText::SetCellSize(float cellSize)
{
	if (cellSize != m_cellSize)
	{
		Clear();
		m_cellSize = cellSize;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SCCombatText::Clear()
{
	for (CombatTextCell const& cell : m_cells)
	{
		m_cellIndexByLookup[cell.m_lookupIndex] = -1;
	}
	m_cells.clear();
	m_biggestRecentDamage = 0.f;
}
