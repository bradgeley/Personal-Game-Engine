// Bradley Christensen - 2022-2026
#include "SDebugCommands.h"
#include "CAbility.h"
#include "CPlaceable.h"
#include "EnemyAffixDef.h"
#include "EntityDef.h"
#include "GameCommon.h"
#include "SCEntityFactory.h"
#include "SCRunData.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Core/NameTable.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/Events/EventSystem.h"
#include "Engine/Math/MathUtils.h"



//----------------------------------------------------------------------------------------------------------------------
void SDebugCommands::Startup()
{
	DevConsoleUtils::AddDevConsoleCommand("Spawn", &SDebugCommands::Spawn, "name", DevConsoleArgType::String, "count", DevConsoleArgType::Int, "affix", DevConsoleArgType::Name); // With an affix, spawns rare enemies that all have it
	DevConsoleUtils::AddDevConsoleCommand("DumpEntityDebug", &SDebugCommands::DumpEntityDebug);
	DevConsoleUtils::AddDevConsoleCommand("SetDebugPlacementEntity", &SDebugCommands::SetDebugPlacementEntity, "name", DevConsoleArgType::String);
	DevConsoleUtils::AddDevConsoleCommand("SlowAllEnemies", &SDebugCommands::SlowAllEnemies, "duration", DevConsoleArgType::Float);
	DevConsoleUtils::AddDevConsoleCommand("KillAll", &SDebugCommands::KillAll);
	DevConsoleUtils::AddDevConsoleCommand("DestroyAllEntities", &SDebugCommands::DestroyAllEntities);
	DevConsoleUtils::AddDevConsoleCommand("God", &SDebugCommands::God); // Toggles god mode
	DevConsoleUtils::AddDevConsoleCommand("UnlockAllMods", &SDebugCommands::UnlockAllMods);
	DevConsoleUtils::AddDevConsoleCommand("Unlock", &SDebugCommands::Unlock, "name", DevConsoleArgType::Name);
	DevConsoleUtils::AddDevConsoleCommand("DumpNameTable", &SDebugCommands::DumpNameTable);
	DevConsoleUtils::AddDevConsoleCommand("SetSeed", &SDebugCommands::SetSeed, "seed", DevConsoleArgType::UInt, "mapGenName", DevConsoleArgType::Name);
	DevConsoleUtils::AddDevConsoleCommand("SetTargetPriority", &SDebugCommands::SetTargetPriority, "priority", DevConsoleArgType::String);

	m_ignoreRun = true;
}



//----------------------------------------------------------------------------------------------------------------------
void SDebugCommands::Shutdown() const
{
	DevConsoleUtils::RemoveDevConsoleCommand("Spawn", &SDebugCommands::Spawn);
	DevConsoleUtils::RemoveDevConsoleCommand("DumpEntityDebug", &SDebugCommands::DumpEntityDebug);
	DevConsoleUtils::RemoveDevConsoleCommand("SetDebugPlacementEntity", &SDebugCommands::SetDebugPlacementEntity);
	DevConsoleUtils::RemoveDevConsoleCommand("SlowAllEnemies", &SDebugCommands::SlowAllEnemies);
	DevConsoleUtils::RemoveDevConsoleCommand("KillAll", &SDebugCommands::KillAll);
	DevConsoleUtils::RemoveDevConsoleCommand("DestroyAllEntities", &SDebugCommands::DestroyAllEntities);
	DevConsoleUtils::RemoveDevConsoleCommand("God", &SDebugCommands::God);
	DevConsoleUtils::RemoveDevConsoleCommand("UnlockAllMods", &SDebugCommands::UnlockAllMods);
	DevConsoleUtils::RemoveDevConsoleCommand("Unlock", &SDebugCommands::Unlock);
	DevConsoleUtils::RemoveDevConsoleCommand("DumpNameTable", &SDebugCommands::DumpNameTable);
	DevConsoleUtils::RemoveDevConsoleCommand("SetSeed", &SDebugCommands::SetSeed);
	DevConsoleUtils::RemoveDevConsoleCommand("SetTargetPriority", &SDebugCommands::SetTargetPriority);
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugCommands::Spawn(NamedProperties& args)
{
	std::string name = args.Get("name", "");
	EntityDef const* def = EntityDef::GetEntityDef(name);
	if (!def)
	{
		DevConsoleUtils::LogError("No EntityDef found with name \"%s\"", name.c_str());
		return true;
	}

	Name const affixName = args.Get<Name>("affix", Name::Invalid);
	bool const hasForcedAffix = affixName.IsValid();
	if (hasForcedAffix && EnemyAffixDef::GetAffixDef(affixName) == nullptr)
	{
		DevConsoleUtils::LogError("No enemy affix found with name \"%s\"", affixName.ToCStr());
		return true;
	}

	SCWorld const& world = g_ecs->GetSingleton<SCWorld>();
	SCEntityFactory& factory = g_ecs->GetSingleton<SCEntityFactory>();
	RandomNumberGenerator& rng = *g_ecs->GetSingleton<SCRandomNumberGenerator>().GetRNG();

	int spawnCount = args.Get("count", 1);
	spawnCount = MathUtils::Clamp(spawnCount, 0, static_cast<int>(MAX_ENTITIES) - g_ecs->Count() + 1); // + 1 to show one error message if spawning past MAX_ENTITIES
	for (int i = 0; i < spawnCount; i++)
	{
		SpawnInfo spawnInfo;
		spawnInfo.m_def = def;
		spawnInfo.m_spawnPos = world.GetRandomSpawnLocation(rng);

		bool isBoss = spawnInfo.m_def->IsBoss();

		if (!isBoss)
		{
			float rarityRoll = rng.GetRandomFloatZeroToOne();

			if (hasForcedAffix || rarityRoll < StaticGameSettings::s_baseRareEnemyChance)
			{
				spawnInfo.m_forcedAffixName = affixName;
				spawnInfo.m_numAffixes = hasForcedAffix ? 1 : 0;
				spawnInfo.m_outlineTint = StaticGameSettings::s_rareEnemyOutlineTint;
				spawnInfo.m_spawnHealthMultiplier = StaticGameSettings::s_rareEnemyHealthMultiplier;
				spawnInfo.m_spawnSpeedMultiplier = StaticGameSettings::s_rareEnemySpeedMultiplier;
				spawnInfo.m_spawnScale = StaticGameSettings::s_rareEnemySizeMultiplier;
				spawnInfo.m_rarity = EnemyRarity::Rare;
			}
			else if (rarityRoll < StaticGameSettings::s_baseMagicEnemyChance)
			{
				spawnInfo.m_outlineTint = StaticGameSettings::s_magicEnemyOutlineTint;
				spawnInfo.m_spawnHealthMultiplier = StaticGameSettings::s_magicEnemyHealthMultiplier;
				spawnInfo.m_spawnSpeedMultiplier = StaticGameSettings::s_magicEnemySpeedMultiplier;
				spawnInfo.m_spawnScale = StaticGameSettings::s_magicEnemySizeMultiplier;
				spawnInfo.m_rarity = EnemyRarity::Magic;
			}
		}

		factory.m_entitiesToSpawn.push_back(spawnInfo);
	}
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugCommands::DumpEntityDebug(NamedProperties&)
{
	auto& debugStorage = g_ecs->GetArrayStorage<CEntityName>();
	for (auto it = g_ecs->IterateAll<CEntityName>(); it.IsValid(); ++it)
	{
		CEntityName const& debugComp = debugStorage[it];
		EntityID entityID = it.GetEntityID();
		DevConsoleUtils::Log(Rgba8::Coral, "Entity %i, gen %i: %s", entityID.GetIndex(), entityID.GetGeneration(), debugComp.m_defName.ToCStr());
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugCommands::SetDebugPlacementEntity(NamedProperties& args)
{
	std::string name = args.Get("name", "");
	EntityDef const* def = EntityDef::GetEntityDef(name);
	if (!def)
	{
		DevConsoleUtils::LogError("No EntityDef found with name \"%s\"", name.c_str());
		return false;
	}

	SCDebug& scDebug = g_ecs->GetSingleton<SCDebug>();
	scDebug.m_debugPlacementEntityName = name;
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugCommands::SlowAllEnemies(NamedProperties& args)
{
	auto& timeStorage = g_ecs->GetArrayStorage<CTime>();
	float duration = args.Get("duration", 5.f);

	for (auto it = g_ecs->IterateAll<CTime>(); it.IsValid(); ++it)
	{
		CTime& time = timeStorage[it];
		time.m_remainingSlowDuration += duration;
	}

	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugCommands::KillAll(NamedProperties&)
{
	for (auto it = g_ecs->IterateAll<CHealth>(); it.IsValid(); ++it)
	{
		CHealth& health = g_ecs->GetArrayStorage<CHealth>()[it];
		health.m_currentHealth = -1'000'000.f;
	}

	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugCommands::DestroyAllEntities(NamedProperties&)
{
	g_ecs->DestroyAllEntities();
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugCommands::God(NamedProperties&)
{
	RunData& runData = *g_ecs->GetSingleton<SCRunData>().m_data;
	runData.m_godMode = !runData.m_godMode;
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugCommands::UnlockAllMods(NamedProperties&)
{
	SCRunData const& runData = g_ecs->GetSingleton<SCRunData>();

	for (auto& mod : runData.m_data->m_runModifierPool.m_runModifierDefs)
	{
		if (mod->m_name == Name::Invalid)
		{
			continue;
		}

		bool alreadyUnlocked = false;
		for (auto& activeMod : runData.m_data->m_activeRunModifiers)
		{
			if (activeMod->m_def.m_name == mod->m_name)
			{
				activeMod->m_level = mod->m_maxLevel;
				alreadyUnlocked = true;
				break;
			}
		}

		if (!alreadyUnlocked)
		{
			RunModifier* newMod = mod->MakeModifierInstance();
			newMod->m_level = mod->m_maxLevel;
			runData.m_data->m_activeRunModifiers.push_back(newMod);
		}
	}

	auto& abilityStorage = g_ecs->GetMapStorage<CAbility>();
	for (GroupIter it = g_ecs->IterateAll<CAbility, CPlaceable>(); it.IsValid(); ++it)
	{
		CAbility& ability = abilityStorage[it];
		ability.m_needsAttributeRebuild = true;
	}

	runData.m_data->m_needsModifierRecalculation = true;

	// Choices already rolled may offer mods that are now maxed, so reroll them
	runData.m_data->m_numActiveModifierChoices = 0;
	runData.m_data->m_modifierChoices.fill(nullptr);

	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugCommands::Unlock(NamedProperties& args)
{
	Name modName = args.Get("name", Name::Invalid);

	SCRunData const& runData = g_ecs->GetSingleton<SCRunData>();

	bool unlockedMod = false;
	for (auto& mod : runData.m_data->m_runModifierPool.m_runModifierDefs)
	{
		if (mod->m_name != modName || mod->m_name == Name::Invalid)
		{
			continue;
		}

		bool alreadyUnlocked = false;
		for (auto& activeMod : runData.m_data->m_activeRunModifiers)
		{
			if (activeMod->m_def.m_name == mod->m_name)
			{
				activeMod->m_level = mod->m_maxLevel;
				alreadyUnlocked = true;
				break;
			}
		}

		if (!alreadyUnlocked)
		{
			RunModifier* newMod = mod->MakeModifierInstance();
			newMod->m_level = mod->m_maxLevel;
			runData.m_data->m_activeRunModifiers.push_back(newMod);
			unlockedMod = true;
		}

		break;
	}

	if (unlockedMod)
	{
		auto& abilityStorage = g_ecs->GetMapStorage<CAbility>();
		for (GroupIter it = g_ecs->IterateAll<CAbility, CPlaceable>(); it.IsValid(); ++it)
		{
			CAbility& ability = abilityStorage[it];
			ability.m_needsAttributeRebuild = true;
		}

		runData.m_data->m_needsModifierRecalculation = true;
	}

	// The choices already rolled may offer this mod, which is now maxed, so reroll them
	runData.m_data->m_numActiveModifierChoices = 0;
	runData.m_data->m_modifierChoices.fill(nullptr);

	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SDebugCommands::DumpNameTable(NamedProperties&)
{
	std::string debugString;
	NameTable::Get().AppendDebugString(debugString);

	DevConsoleUtils::Log(Rgba8::AliceBlue, debugString.c_str());

	return false;
}



//----------------------------------------------------------------------------------------------------------------------
// Sets the run's seed and regenerates this mission's map from it, the way a run started with that seed would.
// Pass mapGenName to use a different map. Handy for A/B perf runs on the same map, since the run's seed is random.
bool SDebugCommands::SetSeed(NamedProperties& args)
{
	SCRunData const& scRunData = g_ecs->GetSingleton<SCRunData>();
	if (!scRunData.m_data)
	{
		DevConsoleUtils::LogError("SetSeed - no run in progress");
		return false;
	}
	RunData& runData = *scRunData.m_data;
	MissionGenData& missionGenData = runData.m_missionGenData[runData.m_missionIndex];

	runData.m_seed = args.Get<uint32_t>("seed", runData.m_seed);
	Name mapGenName = args.Get<Name>("mapGenName", Name::Invalid);
	if (mapGenName != Name::Invalid)
	{
		missionGenData.m_mapName = mapGenName;
	}

	uint32_t missionSeed = runData.m_seed + static_cast<uint32_t>(runData.m_missionIndex);
	NamedProperties generateMapArgs;
	generateMapArgs.Set<Name>("mapGenName", missionGenData.m_mapName);
	generateMapArgs.Set<Name>("biomeName", missionGenData.m_biomeName);
	generateMapArgs.Set<uint32_t>("seed", missionSeed);
	g_eventSystem->FireEvent("GenerateMap", generateMapArgs);

	DevConsoleUtils::Log(Rgba8::AliceBlue, "SetSeed - seed %u, map '%s'", runData.m_seed, missionGenData.m_mapName.ToCStr());
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
// Only towers whose attacks pick a target, the same ones that show the Target row on their card
//
bool SDebugCommands::SetTargetPriority(NamedProperties& args)
{
	std::string priorityName = args.Get("priority", "");

	TargetPriority priority = TargetPriority::Count;
	for (int priorityIndex = 0; priorityIndex < static_cast<int>(TargetPriority::Count); ++priorityIndex)
	{
		TargetPriority candidate = static_cast<TargetPriority>(priorityIndex);
		if (StringUtils::CaseInsensitiveStringEquals()(priorityName, TargetPriorityUtils::GetName(candidate)))
		{
			priority = candidate;
			break;
		}
	}
	if (priority == TargetPriority::Count)
	{
		DevConsoleUtils::LogError("SetTargetPriority - \"%s\" isn't a priority, use First, Last or Rare", priorityName.c_str());
		return false;
	}

	int numTowers = 0;
	for (auto it = g_ecs->IterateAll<CPlaceable, CAbility>(); it.IsValid(); ++it)
	{
		CAbility const* ability = g_ecs->GetComponent<CAbility>(it);
		if (!ability->UsesTargetPriority())
		{
			continue;
		}
		CPlaceable* placeable = g_ecs->GetComponent<CPlaceable>(it);
		placeable->m_targetPriority = priority;
		++numTowers;
	}

	DevConsoleUtils::Log(Rgba8::AliceBlue, "SetTargetPriority - %i towers set to %s", numTowers, TargetPriorityUtils::GetName(priority));
	return false;
}
