// Bradley Christensen - 2022-2026
#pragma once
#include <string>

class AdminSystem;
class BinaryArchive;
struct NamedProperties;
struct RunData;



//----------------------------------------------------------------------------------------------------------------------
// SaveGame
//
// Saves a run and the mission it's in the middle of: every entity, plus the singletons that hold mission state. Loading
// puts each entity back under the same EntityID, so anything that refers to one by ID still works.
//
// Only state that changes during play is saved. The rest comes from the defs, or is rebuilt: abilities and their
// attributes, the flow field, the collision buckets, lighting, and animations (which start over).
//
// Loading goes through the normal state changes. RunState loads the run, then TowerDefenseState starts up as usual and
// loads the mission over the top of it.
//
namespace SaveGame
{
	constexpr char const* s_defaultFilepath = "Save/save.dat";

	// Whether leaving a mission for the main menu saves it first. Resets to true when the game restarts.
	inline bool s_autoSaveOnExitToMenu = true;
	bool ToggleAutoSaveCommand(NamedProperties& args);

	bool DoesSaveExist(std::string const& filepath);

	// Only call this between frames. Returns false, and leaves any existing save alone, if it couldn't be written.
	bool WriteSave(std::string const& filepath, AdminSystem& ecs);

	// Reads the file and leaves whatever state the game is in for the saved one. If the file can't be used this logs
	// why, and nothing changes.
	bool RequestLoad(std::string const& filepath);
	bool LoadCommand(NamedProperties& args); // Console command, for the main menu and during a mission

	// The two halves of a save, in order. The archive has an error afterwards if loading failed.
	void SerializeRun(BinaryArchive& archive, RunData& runData);
	void SerializeMission(BinaryArchive& archive, AdminSystem& ecs);

	// Saves what was just loaded and compares it with the save it came from, to catch anything that was saved but not put
	// back. Only works before the first frame runs. Logs which section is different.
	bool VerifyLoadedSave(BinaryArchive const& loadedArchive, AdminSystem& ecs);
}
