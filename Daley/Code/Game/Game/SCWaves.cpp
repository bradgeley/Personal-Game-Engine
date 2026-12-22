// Bradley Christensen - 2022-2026
#include "SCWaves.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Math/MathUtils.h"



//----------------------------------------------------------------------------------------------------------------------
void LevelWaveGenDef::LoadFromXml(XmlElement const* xmlElement)
{
	XmlElement const* randomWaveStreamElement = xmlElement->FirstChildElement("RandomWaveStream");
	while (randomWaveStreamElement)
	{
		RandomWaveStreamDef randomWaveStreamDef;
		randomWaveStreamDef.m_overTimeSeconds = XmlUtils::ParseXmlAttribute(*randomWaveStreamElement, "time", randomWaveStreamDef.m_overTimeSeconds);
		randomWaveStreamDef.m_minNumEntities = XmlUtils::ParseXmlAttribute(*randomWaveStreamElement, "min", randomWaveStreamDef.m_minNumEntities);
		randomWaveStreamDef.m_maxNumEntities = XmlUtils::ParseXmlAttribute(*randomWaveStreamElement, "max", randomWaveStreamDef.m_maxNumEntities);
		randomWaveStreamDef.m_weight = XmlUtils::ParseXmlAttribute(*randomWaveStreamElement, "weight", randomWaveStreamDef.m_weight);

		std::string tags = XmlUtils::ParseXmlAttribute(*randomWaveStreamElement, "tags", "");
		Strings tagStrings = StringUtils::SplitStringOnDelimiter(tags, ',');
		for (std::string const& tagString : tagStrings)
		{
			randomWaveStreamDef.m_enemyTags.push_back(tagString);
		}

		m_randomWaves.push_back(randomWaveStreamDef);
		randomWaveStreamElement = randomWaveStreamElement->NextSiblingElement("RandomWaveStream");
	}

	XmlElement const* fixedWaveStreamElement = xmlElement->FirstChildElement("FixedWaveStream");
	while (fixedWaveStreamElement)
	{
		FixedWaveStreamDef fixedWaveStreamDef;
		fixedWaveStreamDef.m_waveIndex = XmlUtils::ParseXmlAttribute(*fixedWaveStreamElement, "waveIndex", fixedWaveStreamDef.m_waveIndex);
		fixedWaveStreamDef.m_overTimeSeconds = XmlUtils::ParseXmlAttribute(*fixedWaveStreamElement, "time", fixedWaveStreamDef.m_overTimeSeconds);
		fixedWaveStreamDef.m_recurAfterNumWaves = XmlUtils::ParseXmlAttribute(*fixedWaveStreamElement, "recurAfter", fixedWaveStreamDef.m_recurAfterNumWaves);
		fixedWaveStreamDef.m_numEntities = XmlUtils::ParseXmlAttribute(*fixedWaveStreamElement, "num", fixedWaveStreamDef.m_numEntities);
		fixedWaveStreamDef.m_entityName = XmlUtils::ParseXmlAttribute(*fixedWaveStreamElement, "entity", Name::Invalid);
		fixedWaveStreamDef.m_isBossMapLastWave = XmlUtils::ParseXmlAttribute(*fixedWaveStreamElement, "bossMapLastWave", fixedWaveStreamDef.m_isBossMapLastWave);
		m_fixedWaves.push_back(fixedWaveStreamDef);
		fixedWaveStreamElement = fixedWaveStreamElement->NextSiblingElement("FixedWaveStream");
	}
}



//----------------------------------------------------------------------------------------------------------------------
float LevelWaveGenDef::GetHealthScaling(int waveIndex) const
{
	float waveIndexForScaling = static_cast<float>(waveIndex);
	float multiplyAdditiveHealthScaling = (waveIndexForScaling * m_waveGenModifiers.m_healthMultiplierIncreasePerWave);
	float exponentialHealthScaling = MathUtils::PowF(m_waveGenModifiers.m_healthExponentialScalingPerWave, waveIndexForScaling + 1.f);
	float multaplicativeScaling = m_waveGenModifiers.m_healthMultiplier;
	float healthScaling = (1.f + multiplyAdditiveHealthScaling) * exponentialHealthScaling * multaplicativeScaling;
    return healthScaling;
}



//----------------------------------------------------------------------------------------------------------------------
float LevelWaveGenDef::GetSpeedScaling(int waveIndex) const
{
	float waveIndexForScaling = static_cast<float>(waveIndex);
	float multiplyAdditiveSpeedScaling = 1.f + (waveIndexForScaling * m_waveGenModifiers.m_speedMultiplierIncreasePerWave);
    return multiplyAdditiveSpeedScaling;
}



//----------------------------------------------------------------------------------------------------------------------
float LevelWaveGenDef::GetMagicEnemyChance(int waveIndex) const
{
	float waveIndexForScaling = static_cast<float>(waveIndex);
	float multiplyAdditiveMagicEnemyChance = (waveIndexForScaling * m_waveGenModifiers.m_magicEnemyChanceIncreasePerWave);
	return m_waveGenModifiers.m_magicEnemyChance * (1.f + multiplyAdditiveMagicEnemyChance);
}



//----------------------------------------------------------------------------------------------------------------------
float LevelWaveGenDef::GetRareEnemyChance(int waveIndex) const
{
	float waveIndexForScaling = static_cast<float>(waveIndex);
	float multiplyAdditiveRareEnemyChance = (waveIndexForScaling * m_waveGenModifiers.m_rareEnemyChanceIncreasePerWave);
	return m_waveGenModifiers.m_rareEnemyChance * (1.f + multiplyAdditiveRareEnemyChance);
}



//----------------------------------------------------------------------------------------------------------------------
static int GetNumAffixesForWave(int baseNumAffixes, int waveIndex, int waveInterval)
{
	if (waveInterval <= 0)
	{
		return baseNumAffixes;
	}
	return baseNumAffixes + waveIndex / waveInterval;
}



//----------------------------------------------------------------------------------------------------------------------
int LevelWaveGenDef::GetNumMagicAffixes(int waveIndex) const
{
	return GetNumAffixesForWave(StaticGameSettings::s_magicEnemyBaseNumAffixes, waveIndex, m_waveGenModifiers.m_magicAffixWaveInterval);
}



//----------------------------------------------------------------------------------------------------------------------
int LevelWaveGenDef::GetNumRareAffixes(int waveIndex) const
{
	return GetNumAffixesForWave(StaticGameSettings::s_rareEnemyBaseNumAffixes, waveIndex, m_waveGenModifiers.m_rareAffixWaveInterval);
}



//----------------------------------------------------------------------------------------------------------------------
void WaveStream::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_id, m_entityName, m_numEntities, m_overTimeSeconds);
	archive.Serialize(m_healthMultiplier, m_speedMultiplier, m_magicEnemyChance, m_rareEnemyChance);
	archive.Serialize(m_numMagicAffixes, m_numRareAffixes);
}



//----------------------------------------------------------------------------------------------------------------------
void ActiveWaveStream::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_entityStream, m_numSpawned, m_spawnTimer);
}



//----------------------------------------------------------------------------------------------------------------------
void Wave::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_waveStreams);
}



//----------------------------------------------------------------------------------------------------------------------
void WaveStreamDef::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_overTimeSeconds);
}



//----------------------------------------------------------------------------------------------------------------------
void RandomWaveStreamDef::Serialize(BinaryArchive& archive)
{
	WaveStreamDef::Serialize(archive);
	archive.Serialize(m_minNumEntities, m_maxNumEntities, m_enemyTags, m_weight);
}



//----------------------------------------------------------------------------------------------------------------------
void FixedWaveStreamDef::Serialize(BinaryArchive& archive)
{
	WaveStreamDef::Serialize(archive);
	archive.Serialize(m_waveIndex, m_recurAfterNumWaves, m_entityName, m_numEntities, m_isBossMapLastWave);
}



//----------------------------------------------------------------------------------------------------------------------
void LevelWaveGenModifiers::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_numEntitiesMultiplier, m_entityMultiplierIncreasePerWave, m_waveSpawnRateMultiplier);
	archive.Serialize(m_healthMultiplier, m_healthMultiplierIncreasePerWave, m_healthExponentialScalingPerWave, m_speedMultiplierIncreasePerWave);
	archive.Serialize(m_magicEnemyChance, m_magicEnemyChanceIncreasePerWave, m_rareEnemyChance, m_rareEnemyChanceIncreasePerWave);
	archive.Serialize(m_magicAffixWaveInterval, m_rareAffixWaveInterval);
	// Was whether bosses could be magic or rare. They never can now, but the save layout stays the same
	bool unusedCanBossesHaveRarity = false;
	archive.Serialize(unusedCanBossesHaveRarity);
}



//----------------------------------------------------------------------------------------------------------------------
void LevelWaveGenDef::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_randomWaves, m_fixedWaves, m_waveGenModifiers);
}



//----------------------------------------------------------------------------------------------------------------------
// The waves are saved instead of being generated again, so changes to wave generation don't change a mission in progress
//
void SCWaves::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_wavesStarted, m_wavesFinished, m_waveTimer, m_currentWaveIndex, m_remainingEnemies, m_totalEnemiesSpawned);
	archive.Serialize(m_activeStreams, m_waveGenDef, m_secondsBetweenWaves, m_waves);
}
