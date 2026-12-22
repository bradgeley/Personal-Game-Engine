// Bradley Christensen - 2022-2026
#include "SaveMigration.h"
#include "SaveGame.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/ECS/EntityID.h"
#include "Engine/Math/IntVec2.h"
#include <array>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// How to add a step
//
// When something saved changes, raise SaveGame::s_currentVersion and add a step from the old version to s_steps below.
// It won't compile until there's a step for every version.
//
// A save is a list of sections (Run, Entities, CTransform, ..., Settings, see SaveGame::SerializeRun and
// SerializeMission). A step copies the sections that didn't change as they are, and rewrites the ones that did: it reads
// the old layout and writes the new one. Write the old layout out by hand in the step, never call today's Serialize
// functions, which will keep changing after the step is written.
//
// For example, if version 6 added a float m_veterancyXP to the end of CTower's saved fields:
//
//		static void MigrateFrom5(BinaryArchive& reader, BinaryArchive& writer)
//		{
//			CopySectionsUntil(reader, writer, "CTower");
//
//			reader.BeginSection("CTower");
//			writer.BeginSection("CTower");
//			int numComponents = 0;
//			reader.Serialize(numComponents);
//			writer.Serialize(numComponents);
//			for (int i = 0; i < numComponents; ++i)
//			{
//				EntityID entityID;
//				Name defName;
//				reader.Serialize(entityID, defName);	// Version 5's fields, in version 5's order
//				float veterancyXP = 0.f;				// New field, starts at its default
//				writer.Serialize(entityID, defName, veterancyXP);
//			}
//			reader.EndSection();
//			writer.EndSection();
//
//			CopyRemainingSections(reader, writer);
//		}
//
//		{ 5, "CTower saves veterancy XP", &MigrateFrom5 },
//
// To test a step, keep a save from the old version, load it in the new one, and check the console says it was upgraded.
// Loading checks that every section was read to its end, so a step that reads the old layout wrong fails to load.



//----------------------------------------------------------------------------------------------------------------------
typedef void (*SaveMigrationFunction)(BinaryArchive& reader, BinaryArchive& writer);

struct SaveMigrationStep
{
	uint32_t m_fromVersion = 0; // Upgrades to the version after this one
	char const* m_description = "";
	SaveMigrationFunction m_function = nullptr;
};



//----------------------------------------------------------------------------------------------------------------------
// Copies sections as they are until the next one is sectionName, or until there are none left
//
[[maybe_unused]] static void CopySectionsUntil(BinaryArchive& reader, BinaryArchive& writer, char const* sectionName)
{
	Name nextSectionName = Name::Invalid;
	while (!writer.HasError() && reader.PeekSectionName(nextSectionName) && nextSectionName != Name(sectionName))
	{
		writer.CopySection(reader);
	}
}



//----------------------------------------------------------------------------------------------------------------------
[[maybe_unused]] static void CopyRemainingSections(BinaryArchive& reader, BinaryArchive& writer)
{
	while (!writer.HasError() && !reader.HasError() && !reader.IsAtEnd())
	{
		writer.CopySection(reader);
	}
}



//----------------------------------------------------------------------------------------------------------------------
static void MigrateFrom9(BinaryArchive& reader, BinaryArchive& writer)
{
	CopySectionsUntil(reader, writer, "Tower");

	reader.BeginSection("Tower");
	writer.BeginSection("Tower");
	int numComponents = 0;
	reader.Serialize(numComponents);
	writer.Serialize(numComponents);
	for (int i = 0; i < numComponents && !reader.HasError(); ++i)
	{
		EntityID entityID;
		int numFlavors = 0;
		std::array<Name, 3> flavorNames;
		float experience = 0.f;
		int veterancyLevel = 1;
		reader.Serialize(entityID);
		reader.Serialize(numFlavors, flavorNames);
		reader.Serialize(experience, veterancyLevel);

		// New: no toppings yet
		int numToppings = 0;
		std::array<Name, 4> toppingNames;
		toppingNames.fill(Name::Invalid);
		writer.Serialize(entityID);
		writer.Serialize(numFlavors, flavorNames);
		writer.Serialize(experience, veterancyLevel);
		writer.Serialize(numToppings, toppingNames);
	}
	reader.EndSection();
	writer.EndSection();

	CopyRemainingSections(reader, writer);
}



//----------------------------------------------------------------------------------------------------------------------
static void MigrateFrom10(BinaryArchive& reader, BinaryArchive& writer)
{
	writer.CopySection(reader); // Run, always the first one

	// New section, right after Run: nothing banished yet
	std::vector<Name> banishedNames;
	writer.BeginSection("Banishes");
	writer.Serialize(banishedNames);
	writer.EndSection();

	CopyRemainingSections(reader, writer);
}



//----------------------------------------------------------------------------------------------------------------------
// Copies a WaveStream, adding how many affixes its magic and rare enemies get
//
static void MigrateWaveStreamFrom11(BinaryArchive& reader, BinaryArchive& writer)
{
	int id = 0;
	Name entityName = Name::Invalid;
	int numEntities = 0;
	float overTimeSeconds = 0.f;
	std::array<float, 4> multipliersAndChances = {};
	reader.Serialize(id, entityName, numEntities, overTimeSeconds);
	reader.Serialize(multipliersAndChances);
	writer.Serialize(id, entityName, numEntities, overTimeSeconds);
	writer.Serialize(multipliersAndChances);

	// New: what every wave had before
	int numMagicAffixes = 1;
	int numRareAffixes = 2;
	writer.Serialize(numMagicAffixes, numRareAffixes);
}



//----------------------------------------------------------------------------------------------------------------------
static void CopyTimerFrom11(BinaryArchive& reader, BinaryArchive& writer)
{
	double durationSeconds = 0.0;
	double remainingSeconds = 0.0;
	bool looping = false;
	reader.Serialize(durationSeconds, remainingSeconds, looping);
	writer.Serialize(durationSeconds, remainingSeconds, looping);
}



//----------------------------------------------------------------------------------------------------------------------
// Copies a LevelWaveGenDef, adding how often enemies get more affixes
//
static void MigrateWaveGenDefFrom11(BinaryArchive& reader, BinaryArchive& writer)
{
	uint32_t numRandomWaves = 0;
	reader.Serialize(numRandomWaves);
	writer.Serialize(numRandomWaves);
	for (uint32_t i = 0; i < numRandomWaves && !reader.HasError(); ++i)
	{
		float overTimeSeconds = 0.f;
		int minNumEntities = 0;
		int maxNumEntities = 0;
		std::vector<Name> enemyTags;
		float weight = 0.f;
		reader.Serialize(overTimeSeconds, minNumEntities, maxNumEntities, enemyTags, weight);
		writer.Serialize(overTimeSeconds, minNumEntities, maxNumEntities, enemyTags, weight);
	}

	uint32_t numFixedWaves = 0;
	reader.Serialize(numFixedWaves);
	writer.Serialize(numFixedWaves);
	for (uint32_t i = 0; i < numFixedWaves && !reader.HasError(); ++i)
	{
		float overTimeSeconds = 0.f;
		int waveIndex = 0;
		int recurAfterNumWaves = 0;
		Name entityName = Name::Invalid;
		int numEntities = 0;
		bool isBossMapLastWave = false;
		reader.Serialize(overTimeSeconds, waveIndex, recurAfterNumWaves, entityName, numEntities, isBossMapLastWave);
		writer.Serialize(overTimeSeconds, waveIndex, recurAfterNumWaves, entityName, numEntities, isBossMapLastWave);
	}

	std::array<float, 11> modifiers = {};
	bool unusedCanBossesHaveRarity = false;
	reader.Serialize(modifiers);
	reader.Serialize(unusedCanBossesHaveRarity);

	// New: never, so the saved mission doesn't get harder
	int magicAffixWaveInterval = 0;
	int rareAffixWaveInterval = 0;
	writer.Serialize(modifiers);
	writer.Serialize(magicAffixWaveInterval, rareAffixWaveInterval);
	writer.Serialize(unusedCanBossesHaveRarity);
}



//----------------------------------------------------------------------------------------------------------------------
static void MigrateFrom11(BinaryArchive& reader, BinaryArchive& writer)
{
	CopySectionsUntil(reader, writer, "Enemy");

	reader.BeginSection("Enemy");
	writer.BeginSection("Enemy");
	int numComponents = 0;
	reader.Serialize(numComponents);
	writer.Serialize(numComponents);
	for (int i = 0; i < numComponents && !reader.HasError(); ++i)
	{
		EntityID entityID;
		uint8_t rarity = 0;
		uint8_t numAffixes = 0;
		reader.Serialize(entityID);
		reader.Serialize(rarity, numAffixes);

		// New: only different for enemies that were split, which didn't exist
		float leakDamageMultiplier = 1.f;
		writer.Serialize(entityID);
		writer.Serialize(rarity, numAffixes);
		writer.Serialize(leakDamageMultiplier);
	}
	reader.EndSection();
	writer.EndSection();

	CopySectionsUntil(reader, writer, "Waves");

	reader.BeginSection("Waves");
	writer.BeginSection("Waves");
	bool wavesStarted = false;
	bool wavesFinished = false;
	reader.Serialize(wavesStarted, wavesFinished);
	writer.Serialize(wavesStarted, wavesFinished);
	CopyTimerFrom11(reader, writer);
	int currentWaveIndex = 0;
	int remainingEnemies = 0;
	int totalEnemiesSpawned = 0;
	reader.Serialize(currentWaveIndex, remainingEnemies, totalEnemiesSpawned);
	writer.Serialize(currentWaveIndex, remainingEnemies, totalEnemiesSpawned);

	uint32_t numActiveStreams = 0;
	reader.Serialize(numActiveStreams);
	writer.Serialize(numActiveStreams);
	for (uint32_t i = 0; i < numActiveStreams && !reader.HasError(); ++i)
	{
		MigrateWaveStreamFrom11(reader, writer);
		int numSpawned = 0;
		reader.Serialize(numSpawned);
		writer.Serialize(numSpawned);
		CopyTimerFrom11(reader, writer);
	}

	MigrateWaveGenDefFrom11(reader, writer);

	float secondsBetweenWaves = 0.f;
	uint32_t numWaves = 0;
	reader.Serialize(secondsBetweenWaves, numWaves);
	writer.Serialize(secondsBetweenWaves, numWaves);
	for (uint32_t i = 0; i < numWaves && !reader.HasError(); ++i)
	{
		uint32_t numWaveStreams = 0;
		reader.Serialize(numWaveStreams);
		writer.Serialize(numWaveStreams);
		for (uint32_t streamIndex = 0; streamIndex < numWaveStreams && !reader.HasError(); ++streamIndex)
		{
			MigrateWaveStreamFrom11(reader, writer);
		}
	}
	reader.EndSection();
	writer.EndSection();

	CopyRemainingSections(reader, writer);
}



//----------------------------------------------------------------------------------------------------------------------
// One step per version, oldest first
//
static constexpr std::array<SaveMigrationStep, SaveGame::s_currentVersion - SaveMigration::s_oldestMigratableVersion> s_steps = {
	SaveMigrationStep{ 9, "CTower saves its toppings", &MigrateFrom9 },
	SaveMigrationStep{ 10, "Banished run modifiers are saved", &MigrateFrom10 },
	SaveMigrationStep{ 11, "Enemies have a leak damage multiplier, wave streams have affix counts", &MigrateFrom11 },
};



//----------------------------------------------------------------------------------------------------------------------
static constexpr bool AreStepsInOrder()
{
	for (size_t i = 0; i < s_steps.size(); ++i)
	{
		if (s_steps[i].m_fromVersion != SaveMigration::s_oldestMigratableVersion + i || s_steps[i].m_function == nullptr)
		{
			return false;
		}
	}
	return true;
}

static_assert(AreStepsInOrder(), "s_steps needs exactly one step for each version, in order, from s_oldestMigratableVersion up to SaveGame::s_currentVersion");



//----------------------------------------------------------------------------------------------------------------------
bool SaveMigration::CanMigrate(uint32_t fromVersion)
{
	return fromVersion >= s_oldestMigratableVersion && fromVersion <= SaveGame::s_currentVersion;
}



//----------------------------------------------------------------------------------------------------------------------
std::shared_ptr<BinaryArchive> SaveMigration::Migrate(std::shared_ptr<BinaryArchive> archive, uint32_t fromVersion)
{
	if (!archive || !CanMigrate(fromVersion))
	{
		DevConsoleUtils::LogError("Save migration: can't upgrade from version %u", fromVersion);
		return nullptr;
	}

	for (uint32_t version = fromVersion; version < SaveGame::s_currentVersion; ++version)
	{
		SaveMigrationStep const& step = s_steps[version - s_oldestMigratableVersion];

		BinaryArchive writer;
		writer.ShareNameTable(*archive);
		step.m_function(*archive, writer);

		if (archive->HasError() || writer.HasError())
		{
			std::string const& error = archive->HasError() ? archive->GetError() : writer.GetError();
			DevConsoleUtils::LogError("Save migration: %u -> %u (%s) failed: %s", version, version + 1, step.m_description, error.c_str());
			return nullptr;
		}
		if (!archive->IsAtEnd())
		{
			DevConsoleUtils::LogError("Save migration: %u -> %u (%s) didn't use the whole save", version, version + 1, step.m_description);
			return nullptr;
		}

		archive = std::make_shared<BinaryArchive>(writer.GetBytes());
		if (archive->HasError())
		{
			DevConsoleUtils::LogError("Save migration: %u -> %u (%s) made a save that can't be read: %s", version, version + 1, step.m_description, archive->GetError().c_str());
			return nullptr;
		}
	}
	return archive;
}
