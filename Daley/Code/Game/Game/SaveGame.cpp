// Bradley Christensen - 2022-2026
#include "SaveGame.h"
#include "SaveMigration.h"
#include "AllComponents.h"
#include "EntityDef.h"
#include "MapGeneratorDef.h"
#include "SCCamera.h"
#include "SCDebug.h"
#include "SCEntityFactory.h"
#include "SCFlowField.h"
#include "SCLighting.h"
#include "SCRandomNumberGenerator.h"
#include "SCRenderer.h"
#include "SCRunData.h"
#include "SCTime.h"
#include "SCWaves.h"
#include "SCWorld.h"
#include "SCollisionHash.h"
#include "SDeath.h"
#include "SFlowField.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/FileUtils.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/Events/EventSystem.h"
#include "Engine/Multithreading/Job.h"
#include "Engine/Multithreading/JobSystem.h"
#include "Engine/Time/Time.h"
#include <cstring>
#include <filesystem>
#include <memory>
#include <optional>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// Goes before the archive in the file. See SaveGame::s_currentVersion for when to raise the version.
//
struct SaveFileHeader
{
	static constexpr uint32_t s_magicNumber = 0x53594C44; // "DLYS"

	uint32_t m_magicNumber = s_magicNumber;
	uint32_t m_version = SaveGame::s_currentVersion;
	uint32_t m_checksum = 0; // Of everything after the header
};



//----------------------------------------------------------------------------------------------------------------------
// FNV-1a
//
static uint32_t CalculateChecksum(uint8_t const* data, size_t numBytes)
{
	uint32_t hash = 2166136261u;
	for (size_t i = 0; i < numBytes; ++i)
	{
		hash = (hash ^ data[i]) * 16777619u;
	}
	return hash;
}



//----------------------------------------------------------------------------------------------------------------------
// The slow part of a save that doesn't need the ECS: puts the file together, then writes it to disk
//
class WriteSaveFileJob : public Job
{
public:

	virtual void Execute() override;

public:

	// Set before posting
	BinaryArchive const* m_archive = nullptr; // Nothing else can touch it until the job is done
	std::string m_filepath;
	int m_numEntities = 0;
	double m_buildMilliseconds = 0.0; // How long the main thread took to fill in the archive

	// Set by Execute
	std::string m_error; // Empty if it worked
	size_t m_numBytes = 0;
	double m_writeMilliseconds = 0.0;
};



//----------------------------------------------------------------------------------------------------------------------
void WriteSaveFileJob::Execute()
{
	double startSeconds = Time::GetCurrentTimeSeconds();

	std::vector<uint8_t> archiveBytes = m_archive->GetBytes();

	SaveFileHeader header;
	header.m_checksum = CalculateChecksum(archiveBytes.data(), archiveBytes.size());

	std::vector<uint8_t> fileBytes(sizeof(header));
	memcpy(fileBytes.data(), &header, sizeof(header));
	fileBytes.insert(fileBytes.end(), archiveBytes.begin(), archiveBytes.end());
	m_numBytes = fileBytes.size();

	if (!FileUtils::FileReplace(m_filepath, fileBytes.data(), fileBytes.size()))
	{
		m_error = StringUtils::StringF("could not write %s", m_filepath.c_str());
		return;
	}

	m_writeMilliseconds = (Time::GetCurrentTimeSeconds() - startSeconds) * 1000.0;
}



//----------------------------------------------------------------------------------------------------------------------
// Null when no save is being written
//
static std::unique_ptr<WriteSaveFileJob> s_writeSaveFileJob;
static JobID s_writeSaveFileJobID = JobID::Invalid;

// What the job is writing. Kept between saves because allocating this much memory every time is slow.
static BinaryArchive s_saveArchive;



//----------------------------------------------------------------------------------------------------------------------
// Reads the file and checks it's a save this version of the game can load, upgrading it if it's older. Logs an error and
// returns null if it can't be used.
//
static std::shared_ptr<BinaryArchive> ReadSaveFile(std::string const& filepath)
{
	std::vector<uint8_t> fileBytes;
	FileUtils::FileReadToBuffer(filepath, fileBytes);
	if (fileBytes.empty())
	{
		DevConsoleUtils::LogError("Load: could not read %s", filepath.c_str());
		return nullptr;
	}

	SaveFileHeader header;
	if (fileBytes.size() < sizeof(header))
	{
		DevConsoleUtils::LogError("Load: %s is not a save file", filepath.c_str());
		return nullptr;
	}

	memcpy(&header, fileBytes.data(), sizeof(header));
	if (header.m_magicNumber != SaveFileHeader::s_magicNumber)
	{
		DevConsoleUtils::LogError("Load: %s is not a save file", filepath.c_str());
		return nullptr;
	}
	if (!SaveMigration::CanMigrate(header.m_version))
	{
		DevConsoleUtils::LogError("Load: %s is save version %u, which this version of the game (%u) can't load", filepath.c_str(), header.m_version, SaveGame::s_currentVersion);
		return nullptr;
	}

	fileBytes.erase(fileBytes.begin(), fileBytes.begin() + sizeof(header));
	if (CalculateChecksum(fileBytes.data(), fileBytes.size()) != header.m_checksum)
	{
		DevConsoleUtils::LogError("Load: %s is damaged", filepath.c_str());
		return nullptr;
	}

	std::shared_ptr<BinaryArchive> archive = std::make_shared<BinaryArchive>(fileBytes);
	if (archive->HasError())
	{
		DevConsoleUtils::LogError("Load: %s could not be read: %s", filepath.c_str(), archive->GetError().c_str());
		return nullptr;
	}

	if (header.m_version < SaveGame::s_currentVersion)
	{
		archive = SaveMigration::Migrate(archive, header.m_version);
		if (archive)
		{
			DevConsoleUtils::Log(Rgba8::AliceBlue, "Load: upgraded %s from save version %u to %u", filepath.c_str(), header.m_version, SaveGame::s_currentVersion);
		}
	}
	return archive;
}



//----------------------------------------------------------------------------------------------------------------------
// Null if the entity doesn't have a CEntityName
//
static EntityDef const* GetDefForEntity(AdminSystem& ecs, EntityID entityID)
{
	CEntityName const* entityName = ecs.GetComponent<CEntityName>(entityID);
	return entityName ? EntityDef::GetEntityDef(entityName->m_defName) : nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
// Reads or writes which entity the next saved component is on. Returns false if loading can't continue.
//
static bool SerializeComponentOwner(BinaryArchive& archive, AdminSystem const& ecs, EntityID& entityID)
{
	archive.Serialize(entityID);
	if (archive.IsReading() && !archive.HasError() && !ecs.IsValid(entityID))
	{
		archive.SetError("A component is on an entity that doesn't exist");
	}
	return !archive.HasError();
}



//----------------------------------------------------------------------------------------------------------------------
// Saves or loads every component of one type. When loading, each starts as a copy of the entity def's component, which
// supplies whatever its Serialize leaves out. defComponent is null for types that aren't in EntityDef.
//
template <typename CType>
static void SerializeComponents(BinaryArchive& archive, AdminSystem& ecs, char const* sectionName, std::optional<CType> EntityDef::* defComponent)
{
	archive.BeginSection(sectionName);

	int numComponents = ecs.Count<CType>();
	archive.Serialize(numComponents);

	auto& storage = ecs.GetStorage<CType>();

	if (archive.IsWriting())
	{
		for (GroupIter it = ecs.IterateAll<CType>(); it.IsValid(); ++it)
		{
			EntityID entityID = it.GetEntityID();
			SerializeComponentOwner(archive, ecs, entityID);
			storage[it].Serialize(archive);
		}
	}
	else
	{
		for (int i = 0; i < numComponents && !archive.HasError(); ++i)
		{
			EntityID entityID = EntityID::Invalid;
			if (!SerializeComponentOwner(archive, ecs, entityID))
			{
				break;
			}

			EntityDef const* entityDef = (defComponent != nullptr) ? GetDefForEntity(ecs, entityID) : nullptr;
			bool hasDefComponent = entityDef != nullptr && (entityDef->*defComponent).has_value();
			CType* component = hasDefComponent ? ecs.AddComponent<CType>(entityID, *(entityDef->*defComponent)) : ecs.AddComponent<CType>(entityID);
			component->Serialize(archive);
		}
	}

	archive.EndSection();
}



//----------------------------------------------------------------------------------------------------------------------
// Abilities are on their own because rebuilding their attributes takes the entity's tags and the run's modifiers
//
static void SerializeAbilities(BinaryArchive& archive, AdminSystem& ecs, RunData const& runData)
{
	archive.BeginSection("Ability");

	int numComponents = ecs.Count<CAbility>();
	archive.Serialize(numComponents);

	if (archive.IsWriting())
	{
		MapStorage<CAbility>& abilityStorage = ecs.GetMapStorage<CAbility>();
		for (GroupIter it = ecs.IterateAll<CAbility>(); it.IsValid(); ++it)
		{
			EntityID entityID = it.GetEntityID();
			SerializeComponentOwner(archive, ecs, entityID);
			abilityStorage[it].Serialize(archive, ecs.GetComponent<CTower>(entityID), runData);
		}
	}
	else
	{
		for (int i = 0; i < numComponents && !archive.HasError(); ++i)
		{
			EntityID entityID = EntityID::Invalid;
			if (!SerializeComponentOwner(archive, ecs, entityID))
			{
				break;
			}
			ecs.AddComponent<CAbility>(entityID)->Serialize(archive, ecs.GetComponent<CTower>(entityID), runData);
		}
	}

	archive.EndSection();
}



//----------------------------------------------------------------------------------------------------------------------
static void CheckEntityDefExists(BinaryArchive& archive, Name defName)
{
	if (EntityDef::GetEntityDef(defName) == nullptr)
	{
		archive.SetError(StringUtils::StringF("Entity def %s no longer exists", defName.ToCStr()));
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Every entity is made from a def, so an entity whose def is gone can't be loaded
//
static void CheckEntityDefsExist(BinaryArchive& archive, AdminSystem& ecs)
{
	ArrayStorage<CEntityName> const& nameStorage = ecs.GetArrayStorage<CEntityName>();
	for (GroupIter it = ecs.IterateAll<CEntityName>(); it.IsValid(); ++it)
	{
		CheckEntityDefExists(archive, nameStorage[it].m_defName);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Entities that don't exist yet are only known by name, so a missing def would crash later on when they spawn
//
static void CheckFutureEntityDefsExist(BinaryArchive& archive, AdminSystem& ecs)
{
	SCWaves const& waves = ecs.GetSingleton<SCWaves>();
	for (ActiveWaveStream const& activeStream : waves.m_activeStreams)
	{
		CheckEntityDefExists(archive, activeStream.m_entityStream.m_entityName);
	}
	for (Wave const& wave : waves.m_waves)
	{
		for (WaveStream const& stream : wave.m_waveStreams)
		{
			CheckEntityDefExists(archive, stream.m_entityName);
		}
	}

	for (PlaceableTower const& tower : ecs.GetSingleton<SCRunData>().m_data->m_placeableTowers)
	{
		if (tower.m_towerName.IsValid()) // Empty slots don't have one
		{
			CheckEntityDefExists(archive, tower.m_towerName);
		}
	}
	for (TowerPlacementRequest const& request : ecs.GetSingleton<SCEntityFactory>().m_towerPlacements)
	{
		CheckEntityDefExists(archive, request.m_towerEntityName);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Which tower is on each tile. Sets the grid directly because SetTileOccupant asserts if two towers overlap, which could
// happen if a tower's dimensions got bigger in its def since the save.
//
// Also works out which towers are ghosts: theirs are the only occupied tiles that aren't solid.
//
static void RebuildTileOccupancy(AdminSystem& ecs, SCWorld& world)
{
	MapStorage<CPlaceable>& placeableStorage = ecs.GetMapStorage<CPlaceable>();

	for (GroupIter it = ecs.IterateAll<CPlaceable>(); it.IsValid(); ++it)
	{
		CPlaceable& placeable = placeableStorage[it];
		Tile const& botLeftTile = world.m_tiles.Get(placeable.m_botLeftTile);
		placeable.m_isGhost = botLeftTile.IsOccupied() && !botLeftTile.IsSolid();
		EntityID tower = it.GetEntityID();
		IntVec2 topRightTile = placeable.m_botLeftTile + placeable.m_dims - IntVec2::OneVector;

		world.ForEachPlayableTileInRegion(placeable.m_botLeftTile, topRightTile, [&](IntVec2 const& worldCoords)
		{
			world.m_tileOccupancy.Set(worldCoords, tower);
			return true; // keep iterating
		});
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Everything that isn't saved because it can be worked out from what is. Has to happen before the first frame, since
// abilities run before the systems that normally keep these up to date.
//
static void RebuildDerivedState(AdminSystem& ecs)
{
	SCWorld& world = ecs.GetSingleton<SCWorld>();
	RebuildTileOccupancy(ecs, world);

	SFlowField::RebuildFlowField(ecs.GetSingleton<SCFlowField>().m_toGoalFlowField, world);
	world.m_solidnessOfPathTileChanged = false;

	SCollisionHash::BuildEnemyBuckets(ecs);

	// The death animation is only requested on the frame something dies
	ArrayStorage<CDeath> const& deathStorage = ecs.GetArrayStorage<CDeath>();
	ArrayStorage<CAnimation>& animStorage = ecs.GetArrayStorage<CAnimation>();

	for (GroupIter it = ecs.IterateAll<CDeath, CAnimation>(); it.IsValid(); ++it)
	{
		CDeath const& death = deathStorage[it];
		if (death.GetIsDead())
		{
			SDeath::PlayDeathAnimation(animStorage[it], death);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool SaveGame::DoesSaveExist(std::string const& filepath)
{
	return FileUtils::GetFileSize(filepath) > 0;
}



//----------------------------------------------------------------------------------------------------------------------
std::optional<GameMode> SaveGame::GetSavedGameMode(std::string const& filepath)
{
	if (!DoesSaveExist(filepath))
	{
		return std::nullopt;
	}

	std::shared_ptr<BinaryArchive> archive = ReadSaveFile(filepath);
	if (!archive)
	{
		return std::nullopt;
	}

	RunData runData;
	archive->BeginSection("Run");
	runData.SerializeSummary(*archive);
	if (archive->HasError())
	{
		DevConsoleUtils::LogError("Load: %s could not be read: %s", filepath.c_str(), archive->GetError().c_str());
		return std::nullopt;
	}
	return runData.m_mode;
}



//----------------------------------------------------------------------------------------------------------------------
bool SaveGame::IsSaveOutOfDate(std::string const& filepath)
{
	std::vector<uint8_t> fileBytes;
	FileUtils::FileReadToBuffer(filepath, fileBytes);

	SaveFileHeader header;
	if (fileBytes.size() < sizeof(header))
	{
		return false;
	}

	memcpy(&header, fileBytes.data(), sizeof(header));
	return header.m_magicNumber == SaveFileHeader::s_magicNumber && !SaveMigration::CanMigrate(header.m_version);
}



//----------------------------------------------------------------------------------------------------------------------
bool SaveGame::StartSave(std::string const& filepath, AdminSystem& ecs)
{
	UpdateSave(true); // One at a time, they could be to the same file

	double startSeconds = Time::GetCurrentTimeSeconds();

	s_saveArchive.Clear();
	SerializeRun(s_saveArchive, *ecs.GetSingleton<SCRunData>().m_data);
	SerializeMission(s_saveArchive, ecs);
	if (s_saveArchive.HasError())
	{
		DevConsoleUtils::LogError("Save: %s", s_saveArchive.GetError().c_str());
		return false;
	}

	s_writeSaveFileJob = std::make_unique<WriteSaveFileJob>();
	s_writeSaveFileJob->m_archive = &s_saveArchive;
	s_writeSaveFileJob->m_filepath = filepath;
	s_writeSaveFileJob->m_numEntities = ecs.NumEntities();
	s_writeSaveFileJob->m_buildMilliseconds = (Time::GetCurrentTimeSeconds() - startSeconds) * 1000.0;
	s_writeSaveFileJob->SetDeleteAfterCompletion(false); // UpdateSave needs the results

	s_writeSaveFileJobID = g_jobSystem->PostLoadingJob(s_writeSaveFileJob.get());
	if (s_writeSaveFileJobID == JobID::Invalid)
	{
		s_writeSaveFileJob->Execute(); // The job system is shutting down
	}
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
SaveFileStatus SaveGame::UpdateSave(bool waitForIt)
{
	if (!s_writeSaveFileJob)
	{
		return SaveFileStatus::None;
	}
	if (!g_jobSystem->CompleteJob(s_writeSaveFileJobID, waitForIt))
	{
		return SaveFileStatus::Writing;
	}

	std::unique_ptr<WriteSaveFileJob> job = std::move(s_writeSaveFileJob);
	s_writeSaveFileJobID = JobID::Invalid;
	if (!job->m_error.empty())
	{
		DevConsoleUtils::LogError("Save: %s", job->m_error.c_str());
		return SaveFileStatus::Failed;
	}

	DevConsoleUtils::LogSuccess("Saved %i entities to %s (%i KB) in %.1f ms, plus %.1f ms on another thread", job->m_numEntities, job->m_filepath.c_str(), static_cast<int>(job->m_numBytes / 1024), job->m_buildMilliseconds, job->m_writeMilliseconds);
	return SaveFileStatus::Succeeded;
}



//----------------------------------------------------------------------------------------------------------------------
bool SaveGame::RequestLoad(std::string const& filepath)
{
	UpdateSave(true); // It might be the file that's about to be read

	std::shared_ptr<BinaryArchive> archive = ReadSaveFile(filepath);
	if (!archive)
	{
		return false;
	}

	NamedProperties props;
	props.Set<Name>("state", "Run");
	props.Set<bool>("wipe", true);
	props.Set<std::shared_ptr<BinaryArchive>>("saveArchive", archive);
	g_eventSystem->FireEvent("ChangeState", props);
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
void SaveGame::DeleteSave(std::string const& filepath)
{
	UpdateSave(true); // Otherwise a save still being written would put the file back

	std::error_code error;
	bool const wasDeleted = std::filesystem::remove(filepath, error);
	if (error)
	{
		DevConsoleUtils::LogError("Could not delete %s: %s", filepath.c_str(), error.message().c_str());
	}
	else if (wasDeleted)
	{
		DevConsoleUtils::LogSuccess("Deleted %s", filepath.c_str());
		FileUtils::FlushPersistentStorage();
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SaveGame::SerializeRun(BinaryArchive& archive, RunData& runData)
{
	archive.BeginSection("Run");
	runData.Serialize(archive);
	archive.EndSection();

	archive.BeginSection("Banishes");
	runData.SerializeBanishes(archive);
	archive.EndSection();

	if (archive.IsWriting() || archive.HasError())
	{
		return;
	}

	runData.AddMissingAttributes();

	// Starting the mission generates its map before the saved one is loaded over it
	if (runData.m_missionIndex < 0 || runData.m_missionIndex >= static_cast<int>(runData.m_missionGenData.size()))
	{
		archive.SetError("The current mission isn't part of the run");
		return;
	}
	MissionGenData const& missionGenData = runData.m_missionGenData[runData.m_missionIndex];
	if (MapGeneratorDef::GetMapGeneratorDef(missionGenData.m_mapName) == nullptr)
	{
		archive.SetError(StringUtils::StringF("Map %s no longer exists", missionGenData.m_mapName.ToCStr()));
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SaveGame::SerializeMission(BinaryArchive& archive, AdminSystem& ecs)
{
	RunData& runData = *ecs.GetSingleton<SCRunData>().m_data;

	archive.BeginSection("Entities");
	ecs.SerializeEntities(archive);
	archive.EndSection();

	// Names first: the rest need them to find the entity's def. Tags have to be before abilities.
	SerializeComponents<CEntityName>(archive, ecs, "EntityName", nullptr);
	if (archive.IsReading())
	{
		CheckEntityDefsExist(archive, ecs);
	}
	SerializeComponents(archive, ecs, "Tags", &EntityDef::m_tags);
	SerializeComponents(archive, ecs, "Enemy", &EntityDef::m_enemy);
	SerializeComponents(archive, ecs, "Transform", &EntityDef::m_transform);
	SerializeComponents(archive, ecs, "AIController", &EntityDef::m_ai);
	SerializeComponents(archive, ecs, "Movement", &EntityDef::m_movement);
	SerializeComponents(archive, ecs, "Collision", &EntityDef::m_collision);
	SerializeComponents(archive, ecs, "Health", &EntityDef::m_health);
	SerializeComponents(archive, ecs, "Death", &EntityDef::m_death);
	SerializeComponents(archive, ecs, "Lifetime", &EntityDef::m_lifetime);
	SerializeComponents(archive, ecs, "Time", &EntityDef::m_time);
	SerializeComponents(archive, ecs, "Render", &EntityDef::m_render);
	SerializeComponents(archive, ecs, "Animation", &EntityDef::m_animation);
	SerializeComponents(archive, ecs, "Placeable", &EntityDef::m_placeable);
	SerializeComponents(archive, ecs, "Puddle", &EntityDef::m_puddle);
	SerializeComponents(archive, ecs, "Projectile", &EntityDef::m_proj);
	SerializeComponents(archive, ecs, "Tower", &EntityDef::m_tower); // Before abilities: rebuilding their attributes reads the flavors
	SerializeAbilities(archive, ecs, runData);

	archive.BeginSection("World");
	archive.Serialize(ecs.GetSingleton<SCWorld>());
	archive.EndSection();

	archive.BeginSection("Waves");
	archive.Serialize(ecs.GetSingleton<SCWaves>());
	archive.EndSection();

	// These often aren't empty between frames: systems that run after the factory queue things for the next frame
	archive.BeginSection("EntityFactory");
	SCEntityFactory& factory = ecs.GetSingleton<SCEntityFactory>();
	archive.Serialize(factory.m_entitiesToSpawn, factory.m_entitiesToDestroy);
	archive.Serialize(factory.m_towerPlacements, factory.m_towerSwirls, factory.m_towerRemovals);
	archive.EndSection();

	archive.BeginSection("RandomNumberGenerator");
	archive.Serialize(*ecs.GetSingleton<SCRandomNumberGenerator>().GetRNG());
	archive.EndSection();

	archive.BeginSection("Settings");
	SCTime& time = ecs.GetSingleton<SCTime>();
	archive.Serialize(time.m_currentTimeSeconds, time.m_entityTimeDilation);
	SCCamera& camera = ecs.GetSingleton<SCCamera>();
	archive.Serialize(camera.m_worldCamera, camera.m_clampVisionToVisibleWorld);
	archive.Serialize(runData.m_godMode); // In the mission section so older saves still load
	archive.Serialize(ecs.GetSingleton<SCLighting>().m_isLightingEnabled);
	archive.Serialize(ecs.GetSingleton<SCRenderer>().m_isHudEnabled);
	archive.EndSection();

	if (archive.IsReading() && !archive.HasError())
	{
		CheckFutureEntityDefsExist(archive, ecs);
		RebuildDerivedState(ecs);
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool SaveGame::VerifyLoadedSave(BinaryArchive const& loadedArchive, AdminSystem& ecs)
{
	BinaryArchive archive;
	SerializeRun(archive, *ecs.GetSingleton<SCRunData>().m_data);
	SerializeMission(archive, ecs);

	std::vector<BinaryArchiveSection> const& sections = archive.GetSections();
	std::vector<BinaryArchiveSection> const& loadedSections = loadedArchive.GetSections();
	std::vector<uint8_t> const body = archive.GetBody();
	std::vector<uint8_t> const loadedBody = loadedArchive.GetBody();
	for (size_t i = 0; i < sections.size() && i < loadedSections.size(); ++i)
	{
		BinaryArchiveSection const& section = sections[i];
		BinaryArchiveSection const& loadedSection = loadedSections[i];
		size_t sectionSize = section.m_end - section.m_begin;
		size_t loadedSectionSize = loadedSection.m_end - loadedSection.m_begin;
		uint8_t const* sectionBytes = body.data() + section.m_begin;
		uint8_t const* loadedSectionBytes = loadedBody.data() + loadedSection.m_begin;
		if (sectionSize != loadedSectionSize || memcmp(sectionBytes, loadedSectionBytes, sectionSize) != 0)
		{
			DevConsoleUtils::LogError("Load: section %s doesn't match the save after loading it", section.m_name.c_str());
			return false;
		}
	}

	DevConsoleUtils::LogSuccess("Load: everything matches the save");
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
bool SaveGame::LoadCommand(NamedProperties& args)
{
	RequestLoad(args.Get<std::string>("filepath", std::string(s_defaultFilepath)));
	return false;
}
