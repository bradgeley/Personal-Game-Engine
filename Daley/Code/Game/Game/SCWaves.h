// Bradley Christensen - 2022-2026
#pragma once
#include "GameCommon.h"
#include "Engine/Core/Name.h"
#include "Engine/Core/XmlUtils.h"
#include "Engine/Time/Timer.h"
#include <vector>

class BinaryArchive;



//----------------------------------------------------------------------------------------------------------------------
struct WaveStream
{
public:

	bool IsValid() const { return m_entityName.IsValid() && m_numEntities > 0; }
	void Serialize(BinaryArchive& archive);

public:

	int m_id					= -1; // id of the wave stream, unique for each in an entire set of generated waves.
	Name m_entityName			= Name::Invalid;
	int m_numEntities			= 0;
	float m_overTimeSeconds		= 0.f;

	float m_healthMultiplier	= 1.f;
	float m_speedMultiplier		= 1.f;
	float m_magicEnemyChance	= 0.f;
	float m_rareEnemyChance		= 0.f;
	int m_numMagicAffixes		= StaticGameSettings::s_magicEnemyBaseNumAffixes; // How many each magic enemy in the stream gets
	int m_numRareAffixes		= StaticGameSettings::s_rareEnemyBaseNumAffixes;
};



//----------------------------------------------------------------------------------------------------------------------
struct ActiveWaveStream
{
public:

	bool IsComplete() const { return m_numSpawned >= m_entityStream.m_numEntities; }
	void Serialize(BinaryArchive& archive);

public:

	WaveStream m_entityStream;
	int m_numSpawned = 0;
	Timer m_spawnTimer;
};



//----------------------------------------------------------------------------------------------------------------------
struct Wave
{
	void Serialize(BinaryArchive& archive);

	std::vector<WaveStream> m_waveStreams;
};



//----------------------------------------------------------------------------------------------------------------------
struct WaveStreamDef
{
	void Serialize(BinaryArchive& archive);

	float m_overTimeSeconds = 10.f;
};



//----------------------------------------------------------------------------------------------------------------------
// e.g. 20% chance for a wave to have "ant" "small" enemies, between 5 and 10 of them, spawning over 30 seconds
struct RandomWaveStreamDef : public WaveStreamDef
{
	void Serialize(BinaryArchive& archive);

	int m_minNumEntities = 5;
	int m_maxNumEntities = 10;
	std::vector<Name> m_enemyTags;				// Enemy type will be picked randomly from those matching these tags.
	float m_weight = 1.f;						// Affects the chance that this wave type will be picked over others in the level gen def.
};



//----------------------------------------------------------------------------------------------------------------------
// e.g. Guaranteed "AntGeneral" on wave 10, with 10 - 20 flying ants spawning over 30 seconds
// or Guaranteed "AntQueen" every 10 waves, starting on wave 30
struct FixedWaveStreamDef : public WaveStreamDef
{
	void Serialize(BinaryArchive& archive);

	int		m_waveIndex					= 0;		// if -1, this will be ignored unless m_isBossMapLastWave is true, in which case this will only be the last wave of a boss map.
	int		m_recurAfterNumWaves		= -1;		// -1, not recurring. Otherwise, recur every this many waves.
	Name	m_entityName;
	int		m_numEntities				= 0;
	bool	m_isBossMapLastWave		= false;	// If true, this is also the last wave of the boss map, the last map in each biome. Ignores the entity multiplier.
};



//----------------------------------------------------------------------------------------------------------------------
// Wave gen modifiers are applied to waves to change how they are generated.
struct LevelWaveGenModifiers
{
	void Serialize(BinaryArchive& archive);

	float m_numEntitiesMultiplier = 1.f;					// Multiplies the number of entities spawned in the wave by this amount.
	float m_entityMultiplierIncreasePerWave = 0.2f;	// Increase numEntitiesMultiplier by this amount per wave
	float m_waveSpawnRateMultiplier = 1.f;					// Multiplies the spawn rate (both time between waves and stream spawn rate) of waves by this amount (2.0 means twice as fast)
	float m_healthMultiplier = 1.f;							// Multiplies the health of all enemies spawned
	float m_healthMultiplierIncreasePerWave = 0.15f;		// Increase health multiplier by this amount per wave
	float m_healthExponentialScalingPerWave = 1.01f;		// Multaplicative scaling per wave
	float m_speedMultiplierIncreasePerWave = 0.02f;			// Increase speed multiplier by this amount per wave

	// Rarity Settings
	float m_magicEnemyChance = 0.15f;						// Chance for each enemy in the wave to be magic rarity, base chance included (0.1 + s_baseMagicEnemyChance)
	float m_magicEnemyChanceIncreasePerWave = 0.005f;		// Increase magic enemy chance by this amount per wave
	float m_rareEnemyChance = 0.02f;						// Chance for each enemy in the wave to be rare rarity, base chance included (0.01 + s_baseRareEnemyChance)
	float m_rareEnemyChanceIncreasePerWave = 0.002f;		// Increase rare enemy chance by this amount per wave
	int m_magicAffixWaveInterval = 0;						// Magic enemies get 1 more affix every this many waves, 0 to never get more
	int m_rareAffixWaveInterval = 0;						// Rare enemies get 1 more affix every this many waves, 0 to never get more
};



//----------------------------------------------------------------------------------------------------------------------
// Structure that defines how waves will be randomly generated for a level.
// e.g.
// 20% chance for 30-50 “small” and “ant” enemy
// 20 % chance for 10 - 20 “medium” and “ant” enemy
// 5 % chance for 1 “LootGoblin” enemy
// 50 % chance for “small” and “flying” enemies
// Guaranteed AntGeneral on wave 10, with 10 - 20 flying ants
// Guaranteed AntQueen on wave 15
// With 5 ant generals and 100 flying ants
//
// Modifiers:
// e.g.
// All monsters spawned increased by 50%
// All waves spawn 10% faster 
// Every wave, increase the number of monsters spawned by 1%
//
struct LevelWaveGenDef
{
	void LoadFromXml(XmlElement const* xmlElement);

	float GetHealthScaling(int waveIndex) const;
	float GetSpeedScaling(int waveIndex) const;
	float GetMagicEnemyChance(int waveIndex) const;
	float GetRareEnemyChance(int waveIndex) const;
	int GetNumMagicAffixes(int waveIndex) const;
	int GetNumRareAffixes(int waveIndex) const;

	void Serialize(BinaryArchive& archive);

	std::vector<RandomWaveStreamDef> m_randomWaves;
	std::vector<FixedWaveStreamDef> m_fixedWaves;
	LevelWaveGenModifiers m_waveGenModifiers;
};



//----------------------------------------------------------------------------------------------------------------------
class SCWaves
{
public:

	void Serialize(BinaryArchive& archive);

	bool m_wavesStarted = false;
	bool m_wavesFinished = false;
	Timer m_waveTimer;
	int m_currentWaveIndex = 0;
	int m_remainingEnemies = 0;
	int m_totalEnemiesSpawned = 0;
	std::vector<ActiveWaveStream> m_activeStreams;
	
	LevelWaveGenDef m_waveGenDef;

	// Generated Data
	float m_secondsBetweenWaves = 15.f;
	std::vector<Wave> m_waves;
};