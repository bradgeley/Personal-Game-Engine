// Bradley Christensen - 2022-2026
#include "SWaveSpawner.h"
#include "BiomeDef.h"
#include "CommonNames.h"
#include "CTags.h"
#include "EntityDef.h"
#include "GameCommon.h"
#include "MapGeneratorDef.h"
#include "SCEntityFactory.h"
#include "SCWaves.h"
#include "SCWorld.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Events/EventSystem.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Math/Noise.h"
#include "Engine/Math/RandomNumberGenerator.h"
#include "Engine/Performance/ScopedTimer.h"



//----------------------------------------------------------------------------------------------------------------------
void SWaveSpawner::Startup()
{
	AddReadDependencies<SCRunData, SCWorld>();
	AddWriteDependencies<SCWaves, SCEntityFactory, SCRandomNumberGenerator>();

	m_runWhilePaused = false;

	DevConsoleUtils::AddDevConsoleCommand("StartWaves", SWaveSpawner::StartWaves);
	DevConsoleUtils::AddDevConsoleCommand("StopWaves", SWaveSpawner::StopWaves);
	DevConsoleUtils::AddDevConsoleCommand("GenerateWaves", SWaveSpawner::GenerateWaves, "seed", DevConsoleArgType::UInt, "numWaves", DevConsoleArgType::Int, "biomeName", DevConsoleArgType::Name);
	DevConsoleUtils::AddDevConsoleCommand("StressTest", SWaveSpawner::StressTest, "fillMapTower", DevConsoleArgType::Name, "seed", DevConsoleArgType::UInt);
}



//----------------------------------------------------------------------------------------------------------------------
void SWaveSpawner::Shutdown() const
{
	DevConsoleUtils::RemoveDevConsoleCommand("StartWaves", SWaveSpawner::StartWaves);
	DevConsoleUtils::RemoveDevConsoleCommand("StopWaves", SWaveSpawner::StopWaves);
	DevConsoleUtils::RemoveDevConsoleCommand("GenerateWaves", SWaveSpawner::GenerateWaves);
	DevConsoleUtils::RemoveDevConsoleCommand("StressTest", SWaveSpawner::StressTest);
}



//----------------------------------------------------------------------------------------------------------------------
void SWaveSpawner::Run(SystemContext const& context) const
{
	// Read Dependencies
	SCWorld const& world = context.GetSingletonConst<SCWorld>();
	SCRunData const& scRunData = context.GetSingletonConst<SCRunData>();

	// Write Dependencies
	SCWaves& waves = context.GetSingleton<SCWaves>();
	SCEntityFactory& factory = context.GetSingleton<SCEntityFactory>();
	RandomNumberGenerator& rng = *context.GetSingleton<SCRandomNumberGenerator>().GetRNG();

	if (waves.m_wavesFinished || !waves.m_wavesStarted)
	{
		return;
	}

	if (waves.m_currentWaveIndex < waves.m_waves.size())
	{
		int numWavesStarted = waves.m_waveTimer.UpdateAndCount(context.m_deltaSeconds);
		for (int waveIndex = 0; waveIndex < numWavesStarted; ++waveIndex)
		{
			// m_currentWaveIndex already advances once per started wave, so adding waveIndex on top skipped waves
			Wave& wave = waves.m_waves[waves.m_currentWaveIndex];

			StartWave(waves, wave);

			waves.m_currentWaveIndex++;

			if (waves.m_currentWaveIndex >= (int) waves.m_waves.size())
			{
				// no more waves; stop even if the timer counted more this frame, or we'd index past the end
				waves.m_waveTimer.ForceComplete();
				break;
			}
		}
	}

	// Update active streams
	for (int streamIndex = (int) waves.m_activeStreams.size() - 1; streamIndex >= 0; --streamIndex)
	{
		ActiveWaveStream& stream = waves.m_activeStreams[streamIndex];
		int remainingSpawns = stream.m_entityStream.m_numEntities - stream.m_numSpawned;
		int numSpawns = stream.m_spawnTimer.UpdateAndCount(context.m_deltaSeconds);
		numSpawns = MathUtils::Min(numSpawns, remainingSpawns);

		float const& streamHealthMultiplier = stream.m_entityStream.m_healthMultiplier;
		float const& streamSpeedMultiplier = stream.m_entityStream.m_speedMultiplier;

		SpawnInfo spawnInfo;
		spawnInfo.m_def = EntityDef::GetEntityDef(stream.m_entityStream.m_entityName);

		bool canHaveRarity = !spawnInfo.m_def->IsBoss(); // Bosses are never also magic or rare

		float magicEnemyChance = stream.m_entityStream.m_magicEnemyChance; // Already includes the base chance (see LevelWaveGenModifiers)
		float rareEnemyChance = stream.m_entityStream.m_rareEnemyChance;

		for (int spawnIndex = 0; spawnIndex < (int) numSpawns; ++spawnIndex)
		{
			spawnInfo.m_randomSeed = scRunData.m_data->m_seed + waves.m_totalEnemiesSpawned;
			spawnInfo.m_outlineTint = Rgba8::TransparentWhite;
			spawnInfo.m_spawnHealthMultiplier = streamHealthMultiplier;
			spawnInfo.m_spawnSpeedMultiplier = streamSpeedMultiplier;
			spawnInfo.m_spawnScale = 1.f;
			spawnInfo.m_spawnExpMultiplier = 1.f;
			spawnInfo.m_numAffixes = 0;
			spawnInfo.m_rarity = EnemyRarity::Normal;

			if (canHaveRarity)
			{
				int entityPos = stream.m_numSpawned;
				float rarityRoll = Noise::GetNoiseZeroToOne1D(entityPos, stream.m_entityStream.m_id);

				if (rarityRoll < rareEnemyChance)
				{
					spawnInfo.m_numAffixes = stream.m_entityStream.m_numRareAffixes;
					spawnInfo.m_outlineTint = StaticGameSettings::s_rareEnemyOutlineTint;
					spawnInfo.m_spawnHealthMultiplier = streamHealthMultiplier * StaticGameSettings::s_rareEnemyHealthMultiplier;
					spawnInfo.m_spawnSpeedMultiplier = streamSpeedMultiplier * StaticGameSettings::s_rareEnemySpeedMultiplier;
					spawnInfo.m_spawnScale = StaticGameSettings::s_rareEnemySizeMultiplier;
					spawnInfo.m_spawnExpMultiplier = StaticGameSettings::s_rareEnemyExpMultiplier;
					spawnInfo.m_rarity = EnemyRarity::Rare;
				}
				else if (rarityRoll < magicEnemyChance)
				{
					spawnInfo.m_numAffixes = stream.m_entityStream.m_numMagicAffixes;
					spawnInfo.m_outlineTint = StaticGameSettings::s_magicEnemyOutlineTint;
					spawnInfo.m_spawnHealthMultiplier = streamHealthMultiplier * StaticGameSettings::s_magicEnemyHealthMultiplier;
					spawnInfo.m_spawnSpeedMultiplier = streamSpeedMultiplier * StaticGameSettings::s_magicEnemySpeedMultiplier;
					spawnInfo.m_spawnScale = StaticGameSettings::s_magicEnemySizeMultiplier;
					spawnInfo.m_spawnExpMultiplier = StaticGameSettings::s_magicEnemyExpMultiplier;
					spawnInfo.m_rarity = EnemyRarity::Magic;
				}
			}

			spawnInfo.m_spawnPos = world.GetRandomSpawnLocation_SeededNoise(stream.m_numSpawned, stream.m_entityStream.m_id + 1, rng);
			factory.m_entitiesToSpawn.push_back(spawnInfo);
			stream.m_numSpawned++;
			waves.m_totalEnemiesSpawned++;
		}

		if (stream.IsComplete())
		{
			waves.m_activeStreams.erase(waves.m_activeStreams.begin() + streamIndex);
			continue;
		}
	}

	waves.m_remainingEnemies = context.CountComponents<CEnemy>();

	if (waves.m_activeStreams.size() == 0 && waves.m_currentWaveIndex == waves.m_waves.size() && waves.m_remainingEnemies == 0)
	{
		// Waves are complete, including all active streams
		waves.m_wavesFinished = true;
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool SWaveSpawner::StartWaves(NamedProperties&)
{
	SCWaves& waves = g_ecs->GetSingleton<SCWaves>();

	if (waves.m_waves.size() == 0)
	{
		return false;
	}

	waves.m_activeStreams.clear();
	waves.m_wavesStarted = true;
	waves.m_wavesFinished = false;
	waves.m_currentWaveIndex = 0;
	waves.m_totalEnemiesSpawned = 0;

	waves.m_waveTimer = Timer(waves.m_secondsBetweenWaves, true);
	waves.m_waveTimer.ForceComplete(); // First wave starts immediately

	ASSERT_OR_DIE(waves.m_waveTimer.IsComplete(), "Timer did not complete.");

	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SWaveSpawner::StopWaves(NamedProperties&)
{
	SCWaves& waves = g_ecs->GetSingleton<SCWaves>();

	waves.m_activeStreams.clear();
	waves.m_wavesStarted = false;

	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SWaveSpawner::GenerateWaves(NamedProperties& args)
{
	uint32_t seed = args.Get<uint32_t>("seed", 0);
	int numWaves = args.Get<int>("numWaves", 0);
	Name biomeName = args.Get<Name>("biomeName", Name("forest"));

	SCWaves& waves = g_ecs->GetSingleton<SCWaves>();
	SCRunData const& scRunData = g_ecs->GetSingleton<SCRunData>();
	RunData const& runData = *scRunData.m_data;
	GameMode mode = args.Get<GameMode>("mode", runData.m_mode); // The console can't pass a mode, so it uses the current run's

	if (mode == GameMode::Journey)
	{
		MissionGenData const& missionGenData = runData.m_missionGenData[runData.m_missionIndex];

		MapGeneratorDef const* mapGenDef = MapGeneratorDef::GetMapGeneratorDef(missionGenData.m_mapName);
		ASSERT_OR_DIE(mapGenDef != nullptr, StringUtils::StringF("GenerateWaves: Invalid map generator name: %s", missionGenData.m_mapName.ToCStr()).c_str());

		BiomeDef const* biomeDef = BiomeDef::GetBiomeDef(biomeName);
		ASSERT_OR_DIE(biomeDef != nullptr, StringUtils::StringF("GenerateWaves: Invalid biome name: %s", biomeName.ToCStr()).c_str());

		LevelWaveGenDef const& waveGenData = biomeDef->m_waveGenDef;

		GenerateWaves(waves, waveGenData, runData, seed, numWaves);
	}
	else
	{
		GenerateEndlessWaves(waves, runData, seed);
	}

	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SWaveSpawner::StressTest(NamedProperties& args)
{
	SCWaves& waves = g_ecs->GetSingleton<SCWaves>();

	// Optional: regenerate the map from a fixed seed first, so A/B perf runs all use the same map (the run's seed is random)
	uint32_t seed = args.Get<uint32_t>("seed", 0);
	MapGeneratorDef const* seededMapGenDef = (seed != 0) ? MapGeneratorDef::GetRandom(static_cast<int>(seed)) : nullptr;
	if (seededMapGenDef)
	{
		NamedProperties generateMapArgs;
		generateMapArgs.Set<Name>("mapGenName", seededMapGenDef->m_name);
		generateMapArgs.Set<uint32_t>("seed", seed);
		g_eventSystem->FireEvent("GenerateMap", generateMapArgs);
	}

	Name fillMapTower = args.Get<Name>("fillMapTower", Name::Invalid);
	if (fillMapTower != Name::Invalid)
	{
		NamedProperties fillMapArgs;
		fillMapArgs.Set("flavor", fillMapTower);
		g_eventSystem->FireEvent("FillMap", fillMapArgs);
	}

	waves.m_waves.clear();

	Wave wave;
	WaveStream stream;
	stream.m_entityName = Name("BossWaterBug");
	stream.m_healthMultiplier = 1'000'000.f;
#if defined(_DEBUG)
	// Debug is too slow to keep up with an endless stream, so cap it: 10k enemies over a minute of game time
	stream.m_numEntities = 10'000;
	stream.m_overTimeSeconds = 60.f;
#else
	stream.m_numEntities = 1'000'000;
	stream.m_overTimeSeconds = 10'000.f;
#endif
	stream.m_magicEnemyChance = 0.1f;
	stream.m_rareEnemyChance = 0.1f;
	stream.m_speedMultiplier = 1.f;
	stream.m_id = 0;

	wave.m_waveStreams.push_back(stream);
	waves.m_waves.push_back(wave);

	NamedProperties empty;
	g_eventSystem->FireEvent("God", empty);
	g_eventSystem->FireEvent("UnlockAllMods", empty);
	g_eventSystem->FireEvent("StartWaves", empty);

	return false;
}



//----------------------------------------------------------------------------------------------------------------------
void SWaveSpawner::StartWave(SCWaves& waves, Wave& wave)
{
	for (WaveStream const& stream : wave.m_waveStreams)
	{
		if (stream.m_numEntities <= 0)
		{
			continue;
		}

		ActiveWaveStream activeStream;
		activeStream.m_entityStream = stream;
		activeStream.m_numSpawned = 0;
		activeStream.m_spawnTimer = Timer(stream.m_overTimeSeconds / stream.m_numEntities, true);
		activeStream.m_spawnTimer.ForceComplete(); // First wave starts immediately
		waves.m_activeStreams.push_back(activeStream);
	}
}						



//----------------------------------------------------------------------------------------------------------------------
static Name GetRandomEnemyWithTags(std::vector<Name> const& tags, RandomNumberGenerator& rng)
{
	std::vector<Name> matchingEnemies;
	if (EntityDef::GetAllEntityDefsWithTags(tags, matchingEnemies))
	{
		int randomIndex = rng.GetRandomIntInRange(0, (int) matchingEnemies.size() - 1);
		return matchingEnemies[randomIndex];
	}
	else
	{
		ERROR_AND_DIE("GetRandomEnemyWithTags: No entity defs found.");
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SWaveSpawner::GenerateWaves(SCWaves& waves, LevelWaveGenDef const& def, RunData const& runData, uint32_t seed, int numWaves)
{
	ScopedTimer t("GenerateWaves");

	RandomNumberGenerator rng(static_cast<size_t>(seed));

	waves.m_waveGenDef = def;
	waves.m_waves.clear();

	// Apply modifiers
	waves.m_waveGenDef.m_waveGenModifiers.m_healthMultiplier = 1.f + (StaticGameSettings::s_enemyHealthIncreasePerMission * static_cast<float>(runData.m_missionIndex));

	// Seconds Between Waves
	float spawnRateMultiplier = MathUtils::Clamp(waves.m_waveGenDef.m_waveGenModifiers.m_waveSpawnRateMultiplier, 0.01f, 100.f);
	float oneOverSpawnRateMultiplier = 1.f / spawnRateMultiplier;
	waves.m_secondsBetweenWaves = 30.f * oneOverSpawnRateMultiplier;

	// Entity count multiplier
	float numEntitiesMultiplier = waves.m_waveGenDef.m_waveGenModifiers.m_numEntitiesMultiplier;

	int waveStreamsPushed = 0;
	bool isBossMission = runData.IsBossMission();

	// Waves
	for (int waveIndex = 0; waveIndex < numWaves; ++waveIndex)
	{
		Wave wave;

		// Figure out if there is a fixed wave at this index
		for (int fixedWaveIndex = 0; fixedWaveIndex < (int) waves.m_waveGenDef.m_fixedWaves.size(); ++fixedWaveIndex)
		{
			FixedWaveStreamDef const& fixedDef = waves.m_waveGenDef.m_fixedWaves[fixedWaveIndex];

			bool isMatchingWave = fixedDef.m_waveIndex == waveIndex;
			bool isRecurringWave = fixedDef.m_recurAfterNumWaves > 0 && waveIndex >= fixedDef.m_waveIndex && (waveIndex - fixedDef.m_waveIndex) % fixedDef.m_recurAfterNumWaves == 0;
			bool isBossMapLastWave = fixedDef.m_isBossMapLastWave && isBossMission && waveIndex == numWaves - 1;

			if (isMatchingWave || isRecurringWave || isBossMapLastWave)
			{
				WaveStream stream;
				stream.m_id = waveStreamsPushed++;
				stream.m_entityName = fixedDef.m_entityName;
				ASSERT_OR_DIE(EntityDef::GetEntityDef(stream.m_entityName) != nullptr, StringUtils::StringF("Invalid entity name in fixed wave def: %s", stream.m_entityName.ToCStr()).c_str());
				float streamEntitiesMultiplier = isBossMapLastWave ? 1.f : numEntitiesMultiplier; // Otherwise later maps would get several bosses
				stream.m_numEntities = static_cast<int>(static_cast<float>(fixedDef.m_numEntities) * streamEntitiesMultiplier);
				stream.m_numEntities = MathUtils::Max(1, stream.m_numEntities);
				stream.m_overTimeSeconds = fixedDef.m_overTimeSeconds * oneOverSpawnRateMultiplier;
				stream.m_overTimeSeconds = MathUtils::Max(0.f, stream.m_overTimeSeconds);
				stream.m_healthMultiplier = waves.m_waveGenDef.GetHealthScaling(waveIndex);
				stream.m_speedMultiplier = waves.m_waveGenDef.GetSpeedScaling(waveIndex);
				stream.m_magicEnemyChance = waves.m_waveGenDef.GetMagicEnemyChance(waveIndex);
				stream.m_rareEnemyChance = waves.m_waveGenDef.GetRareEnemyChance(waveIndex);
				stream.m_numMagicAffixes = waves.m_waveGenDef.GetNumMagicAffixes(waveIndex);
				stream.m_numRareAffixes = waves.m_waveGenDef.GetNumRareAffixes(waveIndex);
				wave.m_waveStreams.push_back(stream);
			}
		}

		if (!wave.m_waveStreams.empty())
		{
			waves.m_waves.push_back(wave);
			continue;
		}

		ASSERT_OR_DIE(waves.m_waveGenDef.m_randomWaves.size() > 0, StringUtils::StringF("No random waves defined in wave gen def, and there was not a fixed wave for index %i.", waveIndex).c_str());

		// No fixed wave, roll a random one

		// Choose which random wave definition to use based on weights
		float totalWeight = 0.f;
		for (RandomWaveStreamDef const& randomDef : waves.m_waveGenDef.m_randomWaves)
		{
			totalWeight += randomDef.m_weight;
		}

		int chosenRandomDefIndex = -1;
		float roll = rng.GetRandomFloatInRange(0.f, totalWeight);
		float cumulativeWeight = 0.f;
		for (int randomDefIndex = 0; randomDefIndex < (int) waves.m_waveGenDef.m_randomWaves.size(); ++randomDefIndex)
		{
			RandomWaveStreamDef const& randomDef = waves.m_waveGenDef.m_randomWaves[randomDefIndex];
			cumulativeWeight += randomDef.m_weight;

			if (roll <= cumulativeWeight)
			{
				chosenRandomDefIndex = randomDefIndex;
				break;
			}
		}

		ASSERT_OR_DIE(chosenRandomDefIndex != -1, "Failed to choose a random wave def.");

		RandomWaveStreamDef const& randomDef = waves.m_waveGenDef.m_randomWaves[chosenRandomDefIndex];
		WaveStream stream;
		stream.m_id = waveStreamsPushed++;
		stream.m_entityName = GetRandomEnemyWithTags(randomDef.m_enemyTags, rng);
		ASSERT_OR_DIE(EntityDef::GetEntityDef(stream.m_entityName) != nullptr, StringUtils::StringF("Invalid entity name in fixed wave def: %s", stream.m_entityName.ToCStr()).c_str());
		stream.m_numEntities = static_cast<int>(static_cast<float>(rng.GetRandomIntInRange(randomDef.m_minNumEntities, randomDef.m_maxNumEntities)) * numEntitiesMultiplier);
		stream.m_numEntities = MathUtils::Max(1, stream.m_numEntities);
		stream.m_overTimeSeconds = randomDef.m_overTimeSeconds * oneOverSpawnRateMultiplier;
		stream.m_overTimeSeconds = MathUtils::Max(0.f, stream.m_overTimeSeconds);
		stream.m_healthMultiplier = waves.m_waveGenDef.GetHealthScaling(waveIndex);
		stream.m_speedMultiplier = waves.m_waveGenDef.GetSpeedScaling(waveIndex);
		stream.m_magicEnemyChance = waves.m_waveGenDef.GetMagicEnemyChance(waveIndex);
		stream.m_rareEnemyChance = waves.m_waveGenDef.GetRareEnemyChance(waveIndex);
		stream.m_numMagicAffixes = waves.m_waveGenDef.GetNumMagicAffixes(waveIndex);
		stream.m_numRareAffixes = waves.m_waveGenDef.GetNumRareAffixes(waveIndex);
		wave.m_waveStreams.push_back(stream);
		waves.m_waves.push_back(wave);

		numEntitiesMultiplier += waves.m_waveGenDef.m_waveGenModifiers.m_entityMultiplierIncreasePerWave;
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Endless was too hard around waves 10 to 20, so health dips there. The waves before and after are unchanged
//
static float GetEndlessHealthDipMultiplier(int waveIndex)
{
	float waveNumber = static_cast<float>(waveIndex + 1);
	float fadeIn = MathUtils::RangeMapClamped(waveNumber, 5.f, 10.f, 0.f, 1.f);
	float fadeOut = MathUtils::RangeMapClamped(waveNumber, 20.f, 30.f, 1.f, 0.f);
	return 1.f - (StaticGameSettings::s_endlessHealthDip * fadeIn * fadeOut);
}



//----------------------------------------------------------------------------------------------------------------------
void SWaveSpawner::GenerateEndlessWaves(SCWaves& waves, RunData const& runData, uint32_t seed)
{
	LevelWaveGenDef waveGenDef;
	RandomNumberGenerator rng(static_cast<size_t>(seed)); // Seeded so the same run seed gives the same endless waves

	std::vector<Name> bossNames;
	EntityDef::GetAllEntityDefsWithTags({ "boss" }, bossNames);

	int maxEndlessWaves = 1000;
	int bossWaveInterval = 10;

	waveGenDef.m_waveGenModifiers.m_entityMultiplierIncreasePerWave		= StaticGameSettings::s_endlessEntityMultiplierIncreasePerWave; // 10% more enemies per wave
	waveGenDef.m_waveGenModifiers.m_healthMultiplierIncreasePerWave		= StaticGameSettings::s_endlessHealthMultiplierIncreasePerWave;
	waveGenDef.m_waveGenModifiers.m_magicEnemyChance					= StaticGameSettings::s_baseMagicEnemyChance;
	waveGenDef.m_waveGenModifiers.m_magicEnemyChanceIncreasePerWave		= StaticGameSettings::s_magicEnemyChanceIncreasePerWave;
	waveGenDef.m_waveGenModifiers.m_rareEnemyChance						= StaticGameSettings::s_baseRareEnemyChance;
	waveGenDef.m_waveGenModifiers.m_rareEnemyChanceIncreasePerWave		= StaticGameSettings::s_rareEnemyChanceIncreasePerWave;
	waveGenDef.m_waveGenModifiers.m_magicAffixWaveInterval				= StaticGameSettings::s_endlessMagicAffixWaveInterval;
	waveGenDef.m_waveGenModifiers.m_rareAffixWaveInterval				= StaticGameSettings::s_endlessRareAffixWaveInterval;
	waveGenDef.m_waveGenModifiers.m_waveSpawnRateMultiplier				= 1.f;

	// First waves fixed to avoid bad RNG

	FixedWaveStreamDef firstWave;
	firstWave.m_entityName = GetRandomEnemyWithTags({ "small" }, rng);
	firstWave.m_numEntities = 60;
	firstWave.m_overTimeSeconds = 60.f;
	firstWave.m_waveIndex = 0;
	waveGenDef.m_fixedWaves.push_back(firstWave);

	FixedWaveStreamDef secondWave;
	secondWave.m_entityName = GetRandomEnemyWithTags({ "medium" }, rng);
	secondWave.m_numEntities = 30;
	secondWave.m_overTimeSeconds = 60.f;
	secondWave.m_waveIndex = 1;
	waveGenDef.m_fixedWaves.push_back(secondWave);

	FixedWaveStreamDef thirdWave;
	thirdWave.m_entityName = GetRandomEnemyWithTags({ "large" }, rng);
	thirdWave.m_numEntities = 15;
	thirdWave.m_overTimeSeconds = 60.f;
	thirdWave.m_waveIndex = 2;
	waveGenDef.m_fixedWaves.push_back(thirdWave);

	// Bosses
	for (int i = bossWaveInterval - 1; i < maxEndlessWaves && !bossNames.empty(); i += bossWaveInterval)
	{
		FixedWaveStreamDef bossWave;
		bossWave.m_entityName = bossNames[Noise::GetRandomIntInRange(0, (int) bossNames.size() - 1, i, seed)];
		bossWave.m_numEntities = 1;
		bossWave.m_overTimeSeconds = 20.f;
		bossWave.m_waveIndex = i;
		waveGenDef.m_fixedWaves.push_back(bossWave);
	}

	// Random Waves

	RandomWaveStreamDef smallWave;
	smallWave.m_enemyTags = { "small" };
	smallWave.m_minNumEntities = 100;
	smallWave.m_maxNumEntities = 100;
	smallWave.m_overTimeSeconds = 60.f;
	waveGenDef.m_randomWaves.push_back(smallWave);

	RandomWaveStreamDef mediumWave;
	mediumWave.m_enemyTags = { "medium" };
	mediumWave.m_minNumEntities = 50;
	mediumWave.m_maxNumEntities = 50;
	mediumWave.m_overTimeSeconds = 60.f;
	waveGenDef.m_randomWaves.push_back(mediumWave);

	RandomWaveStreamDef largeWave;
	largeWave.m_enemyTags = { "large" };
	largeWave.m_minNumEntities = 25;
	largeWave.m_maxNumEntities = 25;
	largeWave.m_overTimeSeconds = 60.f;
	waveGenDef.m_randomWaves.push_back(largeWave);

	GenerateWaves(waves, waveGenDef, runData, seed, maxEndlessWaves);

	for (int waveIndex = 0; waveIndex < static_cast<int>(waves.m_waves.size()); ++waveIndex)
	{
		float healthDipMultiplier = GetEndlessHealthDipMultiplier(waveIndex);
		for (WaveStream& stream : waves.m_waves[waveIndex].m_waveStreams)
		{
			stream.m_healthMultiplier *= healthDipMultiplier;
		}
	}
}
