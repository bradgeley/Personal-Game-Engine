// Bradley Christensen - 2022-2026
#pragma once
#include <cstdint>
#include <memory>

class BinaryArchive;



//----------------------------------------------------------------------------------------------------------------------
// SaveMigration
//
// Upgrades saves from older versions of the game, one version at a time: a version 5 save goes 5 -> 6 -> 7 and so on
// until it's the current version (SaveGame::s_currentVersion). Each step knows exactly what changed in that one version,
// see SaveMigration.cpp.
//
// The upgraded save is only in memory. It's written back to the file at the next save.
//
namespace SaveMigration
{
	// Saves older than this can't be upgraded. 5 is when migration started, 8 dropped older saves (flavors moved to CTower),
	// 9 dropped version 8 (CPlaceable saves whether a random ghost's flavor is hidden).
	constexpr uint32_t s_oldestMigratableVersion = 9;

	// True for the current version too, since there's nothing to do
	bool CanMigrate(uint32_t fromVersion);

	// The archive is the save file's body, after the header. Returns a new archive in the current version, ready to load,
	// or null if a step failed (this logs which one).
	std::shared_ptr<BinaryArchive> Migrate(std::shared_ptr<BinaryArchive> archive, uint32_t fromVersion);
}
