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
// One step per version, oldest first
//
static constexpr std::array<SaveMigrationStep, SaveGame::s_currentVersion - SaveMigration::s_oldestMigratableVersion> s_steps = {
	SaveMigrationStep{ 9, "CTower saves its toppings", &MigrateFrom9 },
	SaveMigrationStep{ 10, "Banished run modifiers are saved", &MigrateFrom10 },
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
