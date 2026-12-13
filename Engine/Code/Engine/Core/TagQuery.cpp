// Bradley Christensen - 2022-2026
#include "TagQuery.h"
#include "Engine/Core/BinaryArchive.h"



//----------------------------------------------------------------------------------------------------------------------
bool TagQuery::Resolve(uint8_t tags) const
{
	bool hasAnyResult			= (m_hasAnyTags			!= 0) ? (tags & m_hasAnyTags) != 0								: true;
	bool doesNotHaveAnyResult	= (m_doesNotHaveAnyTags	!= 0) ? (tags & m_doesNotHaveAnyTags) == 0						: true;
	bool hasAllResult			= (m_hasAllTags			!= 0) ? (tags & m_hasAllTags) == m_hasAllTags					: true;
	bool doesNotHaveAllResult	= (m_doesNotHaveAllTags	!= 0) ? (tags & m_doesNotHaveAllTags) != m_doesNotHaveAllTags	: true;

	if (m_queryOp == TagQueryOp::Any)
	{
		// Unset categories pass above, which is neutral for All but would make any Any query with an unset category
		// always pass, so only the set categories count here. A query with nothing set has no requirements, so it passes.
		bool hasAnyCategory = (m_hasAnyTags | m_doesNotHaveAnyTags | m_hasAllTags | m_doesNotHaveAllTags) != 0;
		if (!hasAnyCategory)
		{
			return true;
		}
		return (m_hasAnyTags			!= 0 && hasAnyResult)
			|| (m_doesNotHaveAnyTags	!= 0 && doesNotHaveAnyResult)
			|| (m_hasAllTags			!= 0 && hasAllResult)
			|| (m_doesNotHaveAllTags	!= 0 && doesNotHaveAllResult);
	}
	else // All
	{
		return hasAnyResult && doesNotHaveAnyResult && hasAllResult && doesNotHaveAllResult;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void TagQuery::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_queryOp, m_hasAnyTags, m_doesNotHaveAnyTags, m_hasAllTags, m_doesNotHaveAllTags);
}
