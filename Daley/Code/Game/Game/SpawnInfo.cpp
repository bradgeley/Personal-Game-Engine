// Bradley Christensen - 2022-2026
#include "SpawnInfo.h"
#include "EntityDef.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/StringUtils.h"



//----------------------------------------------------------------------------------------------------------------------
bool SpawnInfo::AddSpawnTag(Name tag)
{
	if (m_numSpawnTags >= MAX_SPAWN_TAGS)
	{
		return false;
	}
    m_spawnTags[m_numSpawnTags] = tag;
    ++m_numSpawnTags;
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
void SpawnInfo::Serialize(BinaryArchive& archive)
{
    archive.Serialize(m_randomSeed, m_spawnPos, m_spawnOrientation, m_spawnScale, m_spawnLifetime);
    archive.Serialize(m_spawnHealthMultiplier, m_spawnSpeedMultiplier, m_spawnExpMultiplier, m_numAffixes);
    archive.Serialize(m_baseTint, m_outlineTint, m_numSpawnTags, m_spawnTags);
    archive.Serialize(m_rarity);

    Name defName = m_def ? m_def->m_name : Name::Invalid;
    archive.Serialize(defName);
    if (archive.IsReading() && !archive.HasError())
    {
        m_def = EntityDef::GetEntityDef(defName);
        if (m_def == nullptr)
        {
            archive.SetError(StringUtils::StringF("Entity def %s no longer exists", defName.ToCStr()));
        }
    }
}
