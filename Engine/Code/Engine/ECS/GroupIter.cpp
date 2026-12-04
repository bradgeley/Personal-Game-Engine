// Bradley Christensen - 2022-2026
#include "GroupIter.h"
#include "AdminSystem.h"
#include "SystemContext.h"



//----------------------------------------------------------------------------------------------------------------------
GroupIter::GroupIter(SystemContext const& context)
{
	m_currentIndex = context.m_startEntityID;
	m_endIndex = context.m_endEntityID;
}



//----------------------------------------------------------------------------------------------------------------------
bool GroupIter::IsValid() const
{
	return m_currentIndex <= m_endIndex;
}



//----------------------------------------------------------------------------------------------------------------------
void GroupIter::Next()
{
	// Check the bound before reading: the old do/while read m_entityComposition[m_endIndex + 1], which is past the
	// end of the array when iterating up to the last entity slot
	while (++m_currentIndex <= m_endIndex)
	{
		if ((g_ecs->m_entityComposition[m_currentIndex] & m_groupMask) == m_groupMask)
		{
			return;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
EntityID GroupIter::GetEntityID() const
{
	return EntityID(m_currentIndex, g_ecs->m_entityGeneration[m_currentIndex]);
}



//----------------------------------------------------------------------------------------------------------------------
void GroupIter::operator++()
{
	Next();
}
