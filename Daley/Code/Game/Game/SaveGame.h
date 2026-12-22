// Bradley Christensen - 2022-2026
#pragma once
#include <cstdint>
#include <optional>
#include <string>

class AdminSystem;
class BinaryArchive;
enum class GameMode;
struct NamedProperties;
struct RunData;



//----------------------------------------------------------------------------------------------------------------------
enum class SaveFileStatus : uint8_t
{
	None,
	Writing,
	Succeeded,
	Failed,
};



//----------------------------------------------------------------------------------------------------------------------
// SaveGame
//
// Saves a run and the mission it's in the middle of: every entity, plus the singletons that hold mission state. Loading
// puts each entity back under the same EntityID, so anything that refers to one by ID still works.
//
// Only state that changes during play is saved. The rest comes from the defs, or is rebuilt: abilities and their
// attributes, the flow field, the collision buckets, lighting, and animations (which start over,
// except death animations).
//
// Loading goes through the normal state changes. RunState loads the run, then TowerDefenseState starts up as usual and
// loads the mission over the top of it.
//
namespace SaveGame
{
	//------------------------------------------------------
	// Settings
	//
	constexpr char const* s_defaultFilepath = "Save/save.dat";

	// Raise this whenever anything saved is added, removed or reordered, and add a step to SaveMigration.cpp that upgrades
	// the previous version's saves. Also the third number of the game version (see GameVersion.h).
	constexpr uint32_t s_currentVersion = 12;
	constexpr float s_secondsBetweenAutoSaves = 30.f; // Real time, not counting time spent paused

	//------------------------------------------------------
	// Saving and loading
	//
	bool DoesSaveExist(std::string const& filepath);

	// What kind of run it is, for the main menu. Empty if there's no save, or it can't be used (this logs why).
	std::optional<GameMode> GetSavedGameMode(std::string const& filepath);

	// True if the file is a save, but from a version of the game it can't be upgraded from (too old, or newer than this one)
	bool IsSaveOutOfDate(std::string const& filepath);

	// Copies everything into an archive, then writes the file on another thread. Only call this between frames. Returns
	// false if it couldn't start.
	bool StartSave(std::string const& filepath, AdminSystem& ecs);

	// How the last save is going. Tells you it succeeded or failed once, then it's None until the next save. A save that
	// fails leaves the existing file alone. Wait for it before anything that reads the file, or before the game closes.
	SaveFileStatus UpdateSave(bool waitForIt);

	// Reads the file and leaves whatever state the game is in for the saved one. If the file can't be used this logs
	// why, and nothing changes.
	bool RequestLoad(std::string const& filepath);

	// Waits for any save in progress first, so it can't write the file back afterwards. For when a run ends in defeat
	// and can't be continued.
	void DeleteSave(std::string const& filepath);

	//------------------------------------------------------
	// Save contents, for the game states to call while a save is loading
	//
	// The two halves of a save, in order. The archive has an error afterwards if loading failed.
	void SerializeRun(BinaryArchive& archive, RunData& runData);
	void SerializeMission(BinaryArchive& archive, AdminSystem& ecs);

	// Saves what was just loaded and compares it with the save it came from, to catch anything that was saved but not put
	// back. Only works before the first frame runs. Logs which section is different.
	bool VerifyLoadedSave(BinaryArchive const& loadedArchive, AdminSystem& ecs);

	//------------------------------------------------------
	// Console command, for the main menu and during a mission
	//
	bool LoadCommand(NamedProperties& args);
}
